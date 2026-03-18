
// =============================
//  WOWCube Tilt Game - Main C++ Source
//  Detailed comments for clarity and learning
// =============================

#include <stdint.h> // Standard integer types
#include "AppManager.h" // WOWCube SDK: App management
#include "tilt_beta_1.h" // Main header for this app
#include "native.h" // Platform-specific definitions

// --------------------------------------------------
// Utility: Returns true if the cube is in a screen transition cooldown period
// (prevents rapid screen changes)
bool TiltGridTest::isInScreenTransitionCooldown(uint32_t currentTime) const {
  return (currentTime - this->lastScreenTransitionTime) < kScreenTransitionCooldownMS;
}

// --------------------------------------------------
// Application initialization callback. Called once when the CUB app starts.
// Registers the main game class with the WOWCube runtime.
void OnInit(Cubios::AppManager &appMgr)
{
    TiltGridTest* theApp = new TiltGridTest();
    appMgr.SetApplication(theApp, "AAbbCCddEE"); // Use a unique string ID here
    // Optionally: theApp->InitializeResources(); // Uncomment if you have such a method
}

// --------------------------------------------------
// Message ID used to synchronize the game state across all modules (cubes)
static constexpr uint32_t kPlayerPositionMessageType = 1u;

// --------------------------------------------------
// Rendering and board layout constants for the WOWCube:
// - kScreenSize: Size of one face (pixel width/height)
// - kTilesPerScreen: Number of grid tiles per face (2x2)
// - kTotalScreens: Number of faces on the cube (24)
// - kCellSize: Size of one grid cell in pixels
// - kCellCenterOffset: Center offset for drawing tokens
// - kGridLineThickness: Thickness of grid lines
// - kCircleRadius, kCoinRadius: Radii for player and coin graphics
// - kHudTextY, kHudValueY, kTimerTextY, kTimerValueY: HUD text positions
static constexpr int kScreenSize = 240;
static constexpr int kTilesPerScreen = 2;
static constexpr int kCellsPerScreen = kTilesPerScreen * kTilesPerScreen;
static constexpr int kTotalScreens = 24;
static constexpr int kCellSize = kScreenSize / kTilesPerScreen;
static constexpr int kCellCenterOffset = kCellSize / 2;
static constexpr int kGridLineThickness = 4;
static constexpr int kCircleRadius = 28;
static constexpr int kCoinRadius = 18;
static constexpr int kHudTextY = 18;
static constexpr int kHudValueY = 40;
static constexpr int kTimerTextY = 72;
static constexpr int kTimerValueY = 94;

// --------------------------------------------------
// Color palette for the board, player, coins, hazards, and HUD
static constexpr uint32_t kBackgroundColor = 0xFF111111u;      // Board background
static constexpr uint32_t kGridColor = 0xFF4E5A66u;            // Grid lines
static constexpr uint32_t kGridBorderColor = 0xFF82909Du;      // Grid border
static constexpr uint32_t kPlayerShadowColor = 0xFF203040u;    // Player shadow
static constexpr uint32_t kPlayerFillColor = 0xFFF5C542u;      // Player fill
static constexpr uint32_t kPlayerHighlightColor = 0xFFFFED9Eu; // Player highlight
static constexpr uint32_t kCoinOuterColor = 0xFFE88A10u;       // Coin outer ring
static constexpr uint32_t kCoinInnerColor = 0xFFFFD75Eu;       // Coin center
static constexpr uint32_t kHudTextColor = 0xFFD7E0E8u;         // HUD text
static constexpr uint32_t kBlockedTileColor = 0xFF3A2C2Cu;     // Blocked tile
static constexpr uint32_t kBlockedTileAccentColor = 0xFF705252u; // Blocked tile accent
static constexpr uint32_t kHazardOuterColor = 0xFFB32025u;     // Hazard outer
static constexpr uint32_t kHazardInnerColor = 0xFFFF6A4Du;     // Hazard inner
static constexpr uint32_t kOverlayTextColor = 0xFFF3F0E6u;     // Overlay text

// --------------------------------------------------
// Movement/gameplay tuning constants
constexpr int32_t kTiltThreshold = 20;         // Minimum tilt to trigger movement
constexpr float kAccelSmoothAlpha = 0.3f;      // Smoothing factor for accelerometer
constexpr uint32_t kMoveAnimMS = 220u;         // Move animation duration (ms)
constexpr uint32_t kRunStartTimeMS = 120000u;  // Initial run time (ms)
constexpr uint32_t kMaxTimeMS = 120000u;       // Maximum allowed time (ms)
uint32_t kCoinTimeBonusMS = 4000u;             // Time bonus for collecting a coin

// Small helper because the SDK flags avoid depending on the full standard math
// helpers for such a simple absolute value.
int iabs32(int value)
{
  return value < 0 ? -value : value;
}

// Clamps animation progress to the valid 0..1 range.
float clamp01(float value)
{
  if (value < 0.0f)
  {
    return 0.0f;
  }
  if (value > 1.0f)
  {
    return 1.0f;
  }
  return value;
}

// Small hash helper used to choose repeatable coin locations without storing a
// random generator state on each module.
uint32_t mixBits(uint32_t value)
{
  value ^= value >> 16;
  value *= 0x7FEB352Du;
  value ^= value >> 15;
  value *= 0x846CA68Bu;
  value ^= value >> 16;
  return value;
}

// Converts a small unsigned value into a C string for the on-screen score HUD.
void formatScoreText(uint32_t value, char *buffer)
{
  char reversed[10]{};
  int digitCount = 0;

  do
  {
    reversed[digitCount++] = static_cast<char>('0' + (value % 10u));
    value /= 10u;
  } while (value != 0u && digitCount < 10);

  for (int i = 0; i < digitCount; ++i)
  {
    buffer[i] = reversed[digitCount - 1 - i];
  }
  buffer[digitCount] = '\0';
}

// Encodes a screen-local cell as a single cube-wide cell index.
int encodeCell(int screenID, int x, int y)
{
  return screenID * kCellsPerScreen + y * kTilesPerScreen + x;
}

// Decodes a cube-wide cell index back into screen and local coordinates.
void decodeCell(int cellID, int &screenID, int &x, int &y)
{
  screenID = cellID / kCellsPerScreen;
  const int localCell = cellID % kCellsPerScreen;
  x = localCell % kTilesPerScreen;
  y = localCell / kTilesPerScreen;
}

// Converts the global screen id into the module and local face index that own
// the player right now.
void TiltGridTest::syncOwnerFromCurrentScreen()
{
  this->playerModule = static_cast<uint8_t>(this->currentScreenID / 3);
  this->playerLocalScreen = static_cast<uint8_t>(this->currentScreenID % 3);
}

// Snaps the interpolated draw position to the logical grid location.
void TiltGridTest::snapRenderToGrid()
{
  this->renderX = static_cast<float>(this->gridX);
  this->renderY = static_cast<float>(this->gridY);
}

// Starts a fresh endless run on the current module and resets score, timer,
// and obstacle placement.
void TiltGridTest::resetGame()
{
  // Called to start a new game run. Resets all state to initial values.
  // Reset only per-run stats, keep all-time/session stats persistent
  this->perfMetrics.currentCoinStreak = 0;
  this->perfMetrics.currentSurvivalTimeMS = 0;
  this->perfMetrics.lastCoinCollectTime = 0;
  this->perfMetrics.lastMoveTime = 0;
  this->perfMetrics.totalCoinTimeMS = 0;
  this->perfMetrics.coinCollectionCount = 0;
  this->perfMetrics.totalMoveTimeMS = 0;
  this->perfMetrics.moveTimeCount = 0;
  this->perfMetrics.escapesFromDanger = 0;
  this->perfMetrics.lastScreenID = -1;
  for (int i = 0; i < 24; ++i) {
    this->perfMetrics.totalTimePerScreen[i] = 0;
    this->perfMetrics.screenVisitCount[i] = 0;
  }
  this->perfMetrics.returnsToPreviousScreen = 0;
  this->perfMetrics.nearMisses = 0;
  this->perfMetrics.surroundedEscapes = 0;
  this->perfMetrics.safeMoves = 0;
  this->perfMetrics.riskyMoves = 0;
  this->perfMetrics.idlePeriods = 0;
  this->perfMetrics.specialTileTriggers = 0;
  this->perfMetrics.completedWithTimeLeft = 0;
  this->perfMetrics.completedByTimeout = 0;
  this->gamePhase = GamePhase::Playing;
  this->score = 0; // Starting coin count. Change this for testing.
  this->timeRemainingMS = kRunStartTimeMS; // Main game timer (ms). Adjust kRunStartTimeMS for game length.
  this->smoothAccelX = 0.0f;
  this->smoothAccelY = 0.0f;
  this->isMoving = false;
  this->moveElapsed = 0;
  this->moveFromX = 0.0f;
  this->moveFromY = 0.0f;
  this->moveToX = 0.0f;
  this->moveToY = 0.0f;
  this->lastMoveTime = 0;
  this->currentScreenID = static_cast<int>(this->Module) * 3;
  this->gridX = 0;
  this->gridY = 0;
  this->syncOwnerFromCurrentScreen();
  this->snapRenderToGrid();
  this->placeTargets(); // Randomizes coin, hazard, and blocked tile locations.
  this->broadcastGameState();
}

// Returns the tuning record for the current score band.
// Dynamic difficulty scaling: smoothly increase hazards/blocked tiles with score
TiltGridTest::DifficultyConfig TiltGridTest::getDifficultyConfig(uint16_t score)
{
  // Returns difficulty parameters for a given score (no adaptive logic).
  auto clamp = [](int v, int minV, int maxV) { return v < minV ? minV : (v > maxV ? maxV : v); };

  uint32_t moveCooldown = 0; // 0 disables cooldown (moves are instant)
  uint32_t hazardPenalty = 6000u + clamp((int)score * 100, 0, 4000);
  uint8_t blockedTiles = (uint8_t)clamp(1 + score / 15, 1, kMaxBlockedTiles);
  uint8_t hazardTiles = (uint8_t)clamp(1 + score / 8, 1, kMaxHazardTiles);

  DifficultyConfig config;
  config.moveCooldownMS = moveCooldown;
  config.hazardPenaltyMS = hazardPenalty;
  config.blockedTileCount = blockedTiles;
  config.hazardTileCount = hazardTiles;
  return config;
}

// Returns the tuning record for the active endless run.
TiltGridTest::DifficultyConfig TiltGridTest::getCurrentDifficultyConfig() const
{
  // Adaptive difficulty: use both score and playerSkillLevel
  float skill = this->playerSkillLevel;
  auto clamp = [](int v, int minV, int maxV) { return v < minV ? minV : (v > maxV ? maxV : v); };

  uint32_t moveCooldown = 0; // 0 disables cooldown (moves are instant)
  // Example: uint32_t moveCooldown = 520u - clamp((int)(score * 4 + skill * 20), 0, 300);

  uint32_t hazardPenalty = 6000u + clamp((int)this->score * 100 + (int)(skill * 200), 0, 4000);
  uint8_t blockedTiles = (uint8_t)clamp(1 + this->score / 15 + (int)(skill * 0.5f), 1, kMaxBlockedTiles);
  uint8_t hazardTiles = (uint8_t)clamp(1 + this->score / 8 + (int)(skill * 0.7f), 1, kMaxHazardTiles);

  DifficultyConfig config;
  config.moveCooldownMS = moveCooldown;
  config.hazardPenaltyMS = hazardPenalty;
  config.blockedTileCount = blockedTiles;
  config.hazardTileCount = hazardTiles;
  return config;
}

// Broadcasts the full game state so all modules render the same scene.
void TiltGridTest::broadcastGameState() const
{
  GameStatePacket pkt{};
  pkt.gamePhase = static_cast<uint8_t>(this->gamePhase);
  pkt.moduleID = this->playerModule;
  pkt.screenIndex = this->playerLocalScreen;
  pkt.gridX = static_cast<uint8_t>(this->gridX);
  pkt.gridY = static_cast<uint8_t>(this->gridY);
  pkt.coinScreenID = static_cast<uint8_t>(this->coinScreenID);
  pkt.coinX = static_cast<uint8_t>(this->coinX);
  pkt.coinY = static_cast<uint8_t>(this->coinY);
  pkt.blockedTileCount = this->blockedTileCount;
  for (uint8_t i = 0; i < TiltGridTest::kMaxBlockedTiles; ++i)
  {
    pkt.blockedScreenID[i] = static_cast<uint8_t>(this->blockedScreenIDs[i]);
    pkt.blockedX[i] = static_cast<uint8_t>(this->blockedXs[i]);
    pkt.blockedY[i] = static_cast<uint8_t>(this->blockedYs[i]);
  }
  pkt.hazardTileCount = this->hazardTileCount;
  for (uint8_t i = 0; i < TiltGridTest::kMaxHazardTiles; ++i)
  {
    pkt.hazardScreenID[i] = static_cast<uint8_t>(this->hazardScreenIDs[i]);
    pkt.hazardX[i] = static_cast<uint8_t>(this->hazardXs[i]);
    pkt.hazardY[i] = static_cast<uint8_t>(this->hazardYs[i]);
  }
  pkt.score = this->score;
  pkt.timeRemainingMS = this->timeRemainingMS;

  Cubios::sendPacket(kPlayerPositionMessageType,
                     reinterpret_cast<uint8_t *>(&pkt), sizeof(pkt));
}

// Translates our local edge enum into the SDK constants required by the
// topology API.
int TiltGridTest::getNeighborConstant(Edge edge)
{
  switch (edge)
  {
  case Edge::Top:
    return Cubios::NEIGHBOR_TOP;
  case Edge::Right:
    return Cubios::NEIGHBOR_RIGHT;
  case Edge::Bottom:
    return Cubios::NEIGHBOR_BOTTOM;
  case Edge::Left:
  default:
    return Cubios::NEIGHBOR_LEFT;
  }
}

// Chooses new coin, blocked, and hazard cells using the active difficulty tier
// counts while ensuring they do not overlap the player or each other.
void TiltGridTest::placeTargets()
{
  const int totalCells = kTotalScreens * kCellsPerScreen;
  const DifficultyConfig &config = getCurrentDifficultyConfig();
  const int blockedCount = static_cast<int>(config.blockedTileCount);
  const int hazardCount = static_cast<int>(config.hazardTileCount);
  const int totalSelections = 1 + blockedCount + hazardCount;
  // The seed folds in score and position so the board changes as the
  // run progresses without needing a persistent RNG on every module.
  const uint32_t seed = mixBits(static_cast<uint32_t>(this->score + 1u) *
                                2654435761u +
                                static_cast<uint32_t>(this->currentScreenID) *
                                    2246822519u +
                                static_cast<uint32_t>(this->gridX * 17 +
                                                      this->gridY * 31));
  const int playerCell =
      encodeCell(this->currentScreenID, this->gridX, this->gridY);
  int chosenCells[1 + TiltGridTest::kMaxBlockedTiles +
                  TiltGridTest::kMaxHazardTiles] = {};

  for (int i = 0; i < 1 + TiltGridTest::kMaxBlockedTiles +
                          TiltGridTest::kMaxHazardTiles;
       ++i)
  {
    chosenCells[i] = -1;
  }

  for (int slot = 0; slot < totalSelections; ++slot)
  {
    for (int attempt = 0; attempt < totalCells; ++attempt)
    {
      const int candidate =
          static_cast<int>((seed + static_cast<uint32_t>(slot * 53 + attempt * 37)) %
                           static_cast<uint32_t>(totalCells));
      if (candidate == playerCell)
      {
        continue;
      }

      bool alreadyUsed = false;
      for (int used = 0; used < slot; ++used)
      {
        if (chosenCells[used] == candidate)
        {
          alreadyUsed = true;
          break;
        }
      }
      if (alreadyUsed)
      {
        continue;
      }

      chosenCells[slot] = candidate;
      break;
    }
  }

  decodeCell(chosenCells[0], this->coinScreenID, this->coinX, this->coinY);
  // Debug output for coin placement
  this->blockedTileCount = config.blockedTileCount;
  this->hazardTileCount = config.hazardTileCount;

  for (uint8_t i = 0; i < TiltGridTest::kMaxBlockedTiles; ++i)
  {
    this->blockedScreenIDs[i] = 0;
    this->blockedXs[i] = 0;
    this->blockedYs[i] = 0;
  }

  for (uint8_t i = 0; i < this->blockedTileCount; ++i)
  {
    decodeCell(chosenCells[1 + i], this->blockedScreenIDs[i],
               this->blockedXs[i], this->blockedYs[i]);
  }

  for (uint8_t i = 0; i < TiltGridTest::kMaxHazardTiles; ++i)
  {
    this->hazardScreenIDs[i] = 0;
    this->hazardXs[i] = 0;
    this->hazardYs[i] = 0;
  }

  for (uint8_t i = 0; i < this->hazardTileCount; ++i)
  {
    decodeCell(chosenCells[1 + blockedCount + i], this->hazardScreenIDs[i],
               this->hazardXs[i], this->hazardYs[i]);
  }

  // --- SAFETY CHECK: Ensure player is not on a hazard or blocked tile ---
  // If player is on a hazard or blocked tile after targets are placed, move to a safe cell
  bool moved = false;
  int oldScreen = this->currentScreenID;
  int oldX = this->gridX;
  int oldY = this->gridY;
    if (isBlockedCell(this->currentScreenID, this->gridX, this->gridY) ||
      isHazardCell(this->currentScreenID, this->gridX, this->gridY)) {
    // Try to find a safe cell on the current screen
    bool foundSafe = false;
    for (int x = 0; x < kTilesPerScreen && !foundSafe; ++x) {
      for (int y = 0; y < kTilesPerScreen && !foundSafe; ++y) {
        if (!isBlockedCell(this->currentScreenID, x, y) && !isHazardCell(this->currentScreenID, x, y)) {
          this->gridX = x;
          this->gridY = y;
          foundSafe = true;
          moved = true;
        }
      }
    }
    // If no safe cell found on current screen, search all screens
    if (!foundSafe) {
      for (int screen = 0; screen < kTotalScreens && !foundSafe; ++screen) {
        for (int x = 0; x < kTilesPerScreen && !foundSafe; ++x) {
          for (int y = 0; y < kTilesPerScreen && !foundSafe; ++y) {
            if (!isBlockedCell(screen, x, y) && !isHazardCell(screen, x, y)) {
              this->currentScreenID = screen;
              this->gridX = x;
              this->gridY = y;
              foundSafe = true;
              moved = true;
            }
          }
        }
      }
    }
    // After moving, update playerModule and playerLocalScreen to match new currentScreenID
    this->playerModule = static_cast<uint8_t>(this->currentScreenID / 3);
    this->playerLocalScreen = static_cast<uint8_t>(this->currentScreenID % 3);
    // After moving, snap render position to grid
    this->snapRenderToGrid();
    // Debug output for safety move
    // (debug log removed)
  }
  // Always broadcast state after placing targets, even if no move was made
  this->broadcastGameState();
  // Force local state sync from the broadcast packet (simulate receiving our own broadcast)
  GameStatePacket pkt{};
  pkt.gamePhase = static_cast<uint8_t>(this->gamePhase);
  pkt.moduleID = this->playerModule;
  pkt.screenIndex = this->playerLocalScreen;
  pkt.gridX = static_cast<uint8_t>(this->gridX);
  pkt.gridY = static_cast<uint8_t>(this->gridY);
  pkt.coinScreenID = static_cast<uint8_t>(this->coinScreenID);
  pkt.coinX = static_cast<uint8_t>(this->coinX);
  pkt.coinY = static_cast<uint8_t>(this->coinY);
  pkt.blockedTileCount = this->blockedTileCount;
  for (uint8_t i = 0; i < TiltGridTest::kMaxBlockedTiles; ++i) {
    pkt.blockedScreenID[i] = static_cast<uint8_t>(this->blockedScreenIDs[i]);
    pkt.blockedX[i] = static_cast<uint8_t>(this->blockedXs[i]);
    pkt.blockedY[i] = static_cast<uint8_t>(this->blockedYs[i]);
  }
  pkt.hazardTileCount = this->hazardTileCount;
  for (uint8_t i = 0; i < TiltGridTest::kMaxHazardTiles; ++i) {
    pkt.hazardScreenID[i] = static_cast<uint8_t>(this->hazardScreenIDs[i]);
    pkt.hazardX[i] = static_cast<uint8_t>(this->hazardXs[i]);
    pkt.hazardY[i] = static_cast<uint8_t>(this->hazardYs[i]);
  }
  pkt.score = this->score;
  pkt.timeRemainingMS = this->timeRemainingMS;
  // Simulate receiving our own broadcast
  this->on_Message(kPlayerPositionMessageType, reinterpret_cast<uint8_t*>(&pkt), sizeof(pkt));
}

// Awards a coin when the player lands on it, adds time, and immediately places
// the next one somewhere else on the cube.
bool TiltGridTest::collectCoinIfNeeded()
{
  if (this->currentScreenID != this->coinScreenID || this->gridX != this->coinX ||
      this->gridY != this->coinY)
  {
    return false;
  }


  ++this->score;
  // Adaptive difficulty: reward good performance
  this->playerSkillLevel += 0.15f; // Increase skill for collecting coin
  if (this->playerSkillLevel > 5.0f) this->playerSkillLevel = 5.0f;

  // --- Performance metrics ---
  uint32_t now = this->timeRemainingMS;
  this->perfMetrics.totalCoinsCollected++;
  this->perfMetrics.currentCoinStreak++;
  if (this->perfMetrics.lastCoinCollectTime > 0) {
    uint32_t coinTime = this->perfMetrics.lastCoinCollectTime - now;
    if (this->perfMetrics.fastestCoinTimeMS == 0 || coinTime < this->perfMetrics.fastestCoinTimeMS)
      this->perfMetrics.fastestCoinTimeMS = coinTime;
    if (coinTime > this->perfMetrics.slowestCoinTimeMS)
      this->perfMetrics.slowestCoinTimeMS = coinTime;
    this->perfMetrics.totalCoinTimeMS += coinTime;
    this->perfMetrics.coinCollectionCount++;
  }
  this->perfMetrics.lastCoinCollectTime = now;

  if (this->timeRemainingMS >= kMaxTimeMS - kCoinTimeBonusMS)
  {
    this->timeRemainingMS = kMaxTimeMS;
  }
  else
  {
    this->timeRemainingMS += kCoinTimeBonusMS;
  }

  // Only the owner module updates targets and broadcasts
  if (static_cast<int>(this->Module) == static_cast<int>(this->playerModule)) {
    placeTargets(); // Hazards (and other obstacles) are now moved every time a coin is collected
    this->broadcastGameState();
  }
  return true;
}

// Removes time when the player hits a hazard tile and ends the run if the
// countdown reaches zero.
bool TiltGridTest::applyHazardPenalty()
{
  if (!isHazardCell(this->currentScreenID, this->gridX, this->gridY))
  {
    return false;
  }

  // Adaptive difficulty: penalize for hitting hazard
  this->playerSkillLevel -= 0.25f;
  if (this->playerSkillLevel < 0.0f) this->playerSkillLevel = 0.0f;
  // --- Performance metrics ---
  this->perfMetrics.totalHazardsHit++;
  this->perfMetrics.currentCoinStreak = 0;

  const uint32_t hazardPenaltyMS = getCurrentDifficultyConfig().hazardPenaltyMS;
  if (this->timeRemainingMS <= hazardPenaltyMS)
  {
    this->timeRemainingMS = 0;
    this->gamePhase = GamePhase::GameOver;
  }
  else
  {
    this->timeRemainingMS -= hazardPenaltyMS;
  }
  this->placeTargets();
  return true;
}

// Reports whether the given position is currently blocked.
bool TiltGridTest::isBlockedCell(int screenID, int x, int y) const
{
  for (uint8_t i = 0; i < this->blockedTileCount; ++i)
  {
    if (this->blockedScreenIDs[i] == screenID && this->blockedXs[i] == x &&
        this->blockedYs[i] == y)
    {
      return true;
    }
  }

  return false;
}

// Reports whether the given position is currently a hazard.
bool TiltGridTest::isHazardCell(int screenID, int x, int y) const
{
  for (uint8_t i = 0; i < this->hazardTileCount; ++i)
  {
    if (this->hazardScreenIDs[i] == screenID && this->hazardXs[i] == x &&
        this->hazardYs[i] == y)
    {
      return true;
    }
  }

  return false;
}

TiltGridTest::NeighborDestination
TiltGridTest::resolveNeighborDestination(int screenID, Edge exitEdge,
                                         int tilePos) const
{
  // Default return value means "no valid neighbor found".
  NeighborDestination result{};

  const int module = screenID / 3;
  const int localScreen = screenID % 3;

  // Ask the topology system which face sits across the chosen edge.
  Cubios::TOPOLOGY_faceletInfo_t adjacent{};
  if (Cubios::TOPOLOGY_getAdjacentFacelet(module, localScreen,
                                          getNeighborConstant(exitEdge),
                                          &adjacent) != 0 ||
      !adjacent.connected)
  {
    return result;
  }

  if (adjacent.module < 0 || adjacent.module >= 8 || adjacent.screen < 0 ||
      adjacent.screen >= 3)
  {
    return result;
  }

  // Convert the adjacent module/screen pair into the same global id format
  // used everywhere else in this class.
  result.screenID = adjacent.module * 3 + adjacent.screen;
  if (result.screenID < 0 || result.screenID >= 24)
  {
    result.screenID = -1;
    return result;
  }

  // Find which edge of the destination face points back to the source face.
  int entryEdge = -1;
  for (int candidate = 0; candidate < 4; ++candidate)
  {
    Cubios::TOPOLOGY_faceletInfo_t backLink{};
    if (Cubios::TOPOLOGY_getAdjacentFacelet(
            adjacent.module, adjacent.screen,
            getNeighborConstant(static_cast<Edge>(candidate)),
            &backLink) == 0)
    {
      const int backLinkScreenID = backLink.module * 3 + backLink.screen;
      if (backLinkScreenID == screenID)
      {
        entryEdge = candidate;
        break;
      }
    }
  }

  if (entryEdge < 0)
  {
    entryEdge = (static_cast<int>(exitEdge) + 2) % 4;
  }

  result.entryEdge = static_cast<Edge>(entryEdge);

  // Compare neighboring corners on both faces to determine whether the tile
  // order must be flipped when crossing the edge.
  const Edge perpA =
      (exitEdge == Edge::Top || exitEdge == Edge::Bottom) ? Edge::Left
                                                           : Edge::Top;
  const Edge perpBLo =
      (result.entryEdge == Edge::Top || result.entryEdge == Edge::Bottom)
          ? Edge::Left
          : Edge::Top;
  const Edge perpBHi =
      (result.entryEdge == Edge::Top || result.entryEdge == Edge::Bottom)
          ? Edge::Right
          : Edge::Bottom;

  bool needFlip = false;
  bool flipResolved = false;

  Cubios::TOPOLOGY_faceletInfo_t cornerA{};
  Cubios::TOPOLOGY_faceletInfo_t cornerB{};
  if (Cubios::TOPOLOGY_getAdjacentFacelet(module, localScreen,
                                          getNeighborConstant(perpA),
                                          &cornerA) == 0 &&
      cornerA.connected)
  {
    const int cornerAScreenID = cornerA.module * 3 + cornerA.screen;

    if (Cubios::TOPOLOGY_getAdjacentFacelet(adjacent.module, adjacent.screen,
                                            getNeighborConstant(perpBLo),
                                            &cornerB) == 0 &&
        cornerB.connected &&
        (cornerB.module * 3 + cornerB.screen) == cornerAScreenID)
    {
      needFlip = false;
      flipResolved = true;
    }
    else if (Cubios::TOPOLOGY_getAdjacentFacelet(adjacent.module,
                                                 adjacent.screen,
                                                 getNeighborConstant(perpBHi),
                                                 &cornerB) == 0 &&
             cornerB.connected &&
             (cornerB.module * 3 + cornerB.screen) == cornerAScreenID)
    {
      needFlip = true;
      flipResolved = true;
    }
  }

  if (!flipResolved)
  {
    const Edge perpAHi =
        (exitEdge == Edge::Top || exitEdge == Edge::Bottom) ? Edge::Right
                                                             : Edge::Bottom;
    if (Cubios::TOPOLOGY_getAdjacentFacelet(module, localScreen,
                                            getNeighborConstant(perpAHi),
                                            &cornerA) == 0 &&
        cornerA.connected)
    {
      const int cornerAScreenID = cornerA.module * 3 + cornerA.screen;

      if (Cubios::TOPOLOGY_getAdjacentFacelet(adjacent.module, adjacent.screen,
                                              getNeighborConstant(perpBLo),
                                              &cornerB) == 0 &&
          cornerB.connected &&
          (cornerB.module * 3 + cornerB.screen) == cornerAScreenID)
      {
        needFlip = true;
        flipResolved = true;
      }
      else if (Cubios::TOPOLOGY_getAdjacentFacelet(adjacent.module,
                                                   adjacent.screen,
                                                   getNeighborConstant(perpBHi),
                                                   &cornerB) == 0 &&
               cornerB.connected &&
               (cornerB.module * 3 + cornerB.screen) == cornerAScreenID)
      {
        needFlip = false;
        flipResolved = true;
      }
    }
  }

  // Convert the edge-relative tile position into destination grid coordinates.
  result.entryPos = needFlip ? (kTilesPerScreen - 1 - tilePos) : tilePos;

  switch (result.entryEdge)
  {
  case Edge::Top:
    result.gridX = result.entryPos;
    result.gridY = 0;
    break;
  case Edge::Right:
    result.gridX = kTilesPerScreen - 1;
    result.gridY = result.entryPos;
    break;
  case Edge::Bottom:
    result.gridX = result.entryPos;
    result.gridY = kTilesPerScreen - 1;
    break;
  case Edge::Left:
  default:
    result.gridX = 0;
    result.gridY = result.entryPos;
    break;
  }

  result.valid = true;
  return result;
}

// Starts a local move animation and updates the logical grid position.
bool TiltGridTest::moveInsideCurrentScreen(int newX, int newY,
                                           uint32_t currentTime)
{
  if (isBlockedCell(this->currentScreenID, newX, newY))
  {
    // --- Performance metrics ---
    this->perfMetrics.totalBlockedTilesEncountered++;
    return false;
  }

  this->lastMoveTime = currentTime;
  this->isMoving = true;
  this->moveElapsed = 0;
  this->moveFromX = this->renderX;
  this->moveFromY = this->renderY;
  this->moveToX = static_cast<float>(newX);
  this->moveToY = static_cast<float>(newY);
  this->gridX = newX;
  this->gridY = newY;
  // --- Performance metrics ---
  this->perfMetrics.totalMoves++;
  if (this->perfMetrics.lastMoveTime > 0) {
    uint32_t moveTime = currentTime - this->perfMetrics.lastMoveTime;
    if (this->perfMetrics.fastestMoveMS == 0 || moveTime < this->perfMetrics.fastestMoveMS)
      this->perfMetrics.fastestMoveMS = moveTime;
    if (moveTime > this->perfMetrics.slowestMoveMS)
      this->perfMetrics.slowestMoveMS = moveTime;
    this->perfMetrics.totalMoveTimeMS += moveTime;
    this->perfMetrics.moveTimeCount++;
  }
  this->perfMetrics.lastMoveTime = currentTime;
  // Track screens visited
  if (this->perfMetrics.lastScreenID != this->currentScreenID) {
    this->perfMetrics.totalScreensVisited++;
    this->perfMetrics.lastScreenID = this->currentScreenID;
  }
  return true;
}

// Performs an instant handoff to the neighboring screen when the player exits
// the current face.
bool TiltGridTest::moveAcrossScreen(Edge exitEdge, int tilePos,
                                    uint32_t currentTime)
{
  NeighborDestination dest =
      resolveNeighborDestination(this->currentScreenID, exitEdge, tilePos);
  if (!dest.valid)
  {
    return false;
  }

  if (isBlockedCell(dest.screenID, dest.gridX, dest.gridY))
  {
    return false;
  }

  this->currentScreenID = dest.screenID;
  this->gridX = dest.gridX;
  this->gridY = dest.gridY;
  this->syncOwnerFromCurrentScreen();
  this->snapRenderToGrid();
  this->isMoving = false;
  this->moveElapsed = 0;
  this->moveFromX = this->renderX;
  this->moveFromY = this->renderY;
  this->moveToX = this->renderX;
  this->moveToY = this->renderY;
  this->smoothAccelX = 0.0f;
  this->smoothAccelY = 0.0f;
  this->lastMoveTime = currentTime;
  // Set the last screen transition time for cooldown
  this->lastScreenTransitionTime = currentTime;
  // Crossing faces is resolved instantly, then the landing cell applies the
  // same coin and hazard rules as a normal move.
  collectCoinIfNeeded();
  applyHazardPenalty();
  this->broadcastGameState();
  return true;
}

// Chooses the dominant tilt axis, then attempts a move within the current face
// or across an edge into an adjacent face.
bool TiltGridTest::tryStartMove(uint32_t currentTime)
{

  // Ignore tilt input if in screen transition cooldown
  if (isInScreenTransitionCooldown(currentTime)) {
    return false;
  }

  const int accelX = static_cast<int>(this->smoothAccelX);
  const int accelY = static_cast<int>(this->smoothAccelY);
  const int absAccelX = iabs32(accelX);
  const int absAccelY = iabs32(accelY);

  if (absAccelX <= kTiltThreshold && absAccelY <= kTiltThreshold)
  {
    return false;
  }

  int dx = 0;
  int dy = 0;

  // Only the dominant tilt axis wins, so one physical lean maps to one grid
  // step rather than diagonal movement.
  if (absAccelX >= absAccelY)
  {
    dx = (accelX > 0) ? -1 : 1;
  }
  else
  {
    dy = (accelY > 0) ? -1 : 1;
  }

  const int newX = this->gridX + dx;
  const int newY = this->gridY + dy;

  if (newX >= 0 && newX < kTilesPerScreen && newY >= 0 &&
      newY < kTilesPerScreen)
  {
    return moveInsideCurrentScreen(newX, newY, currentTime);
  }

  Edge exitEdge = Edge::Top;
  int tilePos = 0;
  if (newY < 0)
  {
    exitEdge = Edge::Top;
    tilePos = this->gridX;
  }
  else if (newY >= kTilesPerScreen)
  {
    exitEdge = Edge::Bottom;
    tilePos = this->gridX;
  }
  else if (newX < 0)
  {
    exitEdge = Edge::Left;
    tilePos = this->gridY;
  }
  else
  {
    exitEdge = Edge::Right;
    tilePos = this->gridY;
  }

  return moveAcrossScreen(exitEdge, tilePos, currentTime);
}

// Draws the board background and the 2x2 dividing lines for one screen.
void TiltGridTest::drawGridScreen(uint8_t renderTargetID) const
{
  Cubios::GFX_setRenderTarget(renderTargetID);
  Cubios::GFX_clear(kBackgroundColor);

  Cubios::GFX_drawRectangle(0, 0, kScreenSize, 2, kGridBorderColor);
  Cubios::GFX_drawRectangle(0, 0, 2, kScreenSize, kGridBorderColor);
  Cubios::GFX_drawRectangle(0, kScreenSize - 2, kScreenSize, 2,
                            kGridBorderColor);
  Cubios::GFX_drawRectangle(kScreenSize - 2, 0, 2, kScreenSize,
                            kGridBorderColor);

  Cubios::GFX_drawRectangle(kCellSize - kGridLineThickness / 2, 0,
                            kGridLineThickness, kScreenSize, kGridColor);
  Cubios::GFX_drawRectangle(0, kCellSize - kGridLineThickness / 2,
                            kScreenSize, kGridLineThickness, kGridColor);
}

// Draws the collectible coin on the module/screen that currently owns it.
void TiltGridTest::drawCoin(uint8_t renderTargetID) const
{
  if (this->coinScreenID / 3 != static_cast<int>(this->Module) ||
      renderTargetID != static_cast<uint8_t>(this->coinScreenID % 3))
  {
    return;
  }

  const int centerX = this->coinX * kCellSize + kCellCenterOffset;
  const int centerY = this->coinY * kCellSize + kCellCenterOffset;

  Cubios::GFX_setRenderTarget(renderTargetID);
  Cubios::GFX_drawSolidCircle(centerX, centerY, kCoinRadius, kCoinOuterColor);
  Cubios::GFX_drawSolidCircle(centerX, centerY, kCoinRadius - 7,
                              kCoinInnerColor);
  Cubios::GFX_drawSolidCircle(centerX - 6, centerY - 6, 5,
                              kPlayerHighlightColor);
}

// Draws an immovable blocked tile that the player cannot enter.
void TiltGridTest::drawBlockedTile(uint8_t renderTargetID) const
{
  Cubios::GFX_setRenderTarget(renderTargetID);
  for (uint8_t i = 0; i < this->blockedTileCount; ++i)
  {
    if (this->blockedScreenIDs[i] / 3 != static_cast<int>(this->Module) ||
        renderTargetID != static_cast<uint8_t>(this->blockedScreenIDs[i] % 3))
    {
      continue;
    }

    const int left = this->blockedXs[i] * kCellSize + 18;
    const int top = this->blockedYs[i] * kCellSize + 18;

    Cubios::GFX_drawRectangle(left, top, kCellSize - 36, kCellSize - 36,
                              kBlockedTileColor);
    Cubios::GFX_drawRectangle(left + 12, top + 12, kCellSize - 60,
                              kCellSize - 60, kBlockedTileAccentColor);
  }
}

// Draws a danger tile that costs time when the player lands on it.
void TiltGridTest::drawHazard(uint8_t renderTargetID) const
{
  Cubios::GFX_setRenderTarget(renderTargetID);
  for (uint8_t i = 0; i < this->hazardTileCount; ++i)
  {
    if (this->hazardScreenIDs[i] / 3 != static_cast<int>(this->Module) ||
        renderTargetID != static_cast<uint8_t>(this->hazardScreenIDs[i] % 3))
    {
      continue;
    }

    const int centerX = this->hazardXs[i] * kCellSize + kCellCenterOffset;
    const int centerY = this->hazardYs[i] * kCellSize + kCellCenterOffset;

    Cubios::GFX_drawSolidCircle(centerX, centerY, kCoinRadius + 4,
                                kHazardOuterColor);
    Cubios::GFX_drawSolidCircle(centerX, centerY, kCoinRadius - 4,
                                kHazardInnerColor);
  }
}

// Draws the player token with a simple highlight and shadow for depth.
void TiltGridTest::drawPlayer(uint8_t renderTargetID) const
{
  const int centerX = static_cast<int>(this->renderX * kCellSize) +
                      kCellCenterOffset;
  const int centerY = static_cast<int>(this->renderY * kCellSize) +
                      kCellCenterOffset;

  Cubios::GFX_setRenderTarget(renderTargetID);
  Cubios::GFX_drawSolidCircle(centerX + 4, centerY + 6, kCircleRadius,
                              kPlayerShadowColor);
  Cubios::GFX_drawSolidCircle(centerX, centerY, kCircleRadius, kPlayerFillColor);
  Cubios::GFX_drawSolidCircle(centerX - 10, centerY - 10, 8,
                              kPlayerHighlightColor);
}

// Draws a minimal score readout on every screen.
void TiltGridTest::drawScore(uint8_t renderTargetID) const
{
  char scoreText[11]{};
  formatScoreText(this->score, scoreText);

  Cubios::GFX_setRenderTarget(renderTargetID);
  Cubios::GFX_drawText(120, kHudTextY, 8, 0,
                       Cubios::text_align_t::TEXT_ALIGN_CENTER,
                       kHudTextColor, "COINS");
  Cubios::GFX_drawText(120, kHudValueY, 12, 0,
                       Cubios::text_align_t::TEXT_ALIGN_CENTER,
                       kCoinInnerColor, scoreText);
}

// Draws the countdown timer in seconds.
void TiltGridTest::drawTimer(uint8_t renderTargetID) const
{
  char timerText[11]{};
  formatScoreText((this->timeRemainingMS + 999u) / 1000u, timerText);

  Cubios::GFX_setRenderTarget(renderTargetID);
  Cubios::GFX_drawText(120, kTimerTextY, 8, 0,
                       Cubios::text_align_t::TEXT_ALIGN_CENTER,
                       kHudTextColor, "TIME");
  Cubios::GFX_drawText(120, kTimerValueY, 12, 0,
                       Cubios::text_align_t::TEXT_ALIGN_CENTER,
                       kOverlayTextColor, timerText);

  // Draw BEST label and best coin count below the timer
  Cubios::GFX_drawText(120, kTimerValueY + 24, 8, 0,
                       Cubios::text_align_t::TEXT_ALIGN_CENTER,
                       kHudTextColor, "BEST");
  // Display best coin collected (longestCoinStreak or another best score variable)
  char bestText[11]{};
  formatScoreText(this->perfMetrics.longestCoinStreak, bestText);
  Cubios::GFX_drawText(120, kTimerValueY + 44, 12, 0,
                       Cubios::text_align_t::TEXT_ALIGN_CENTER,
                       kOverlayTextColor, bestText);
}

// Draws the title screen and the final score screen.
void TiltGridTest::drawOverlay(uint8_t renderTargetID) const
{
  char scoreText[11]{};
  formatScoreText(this->score, scoreText);

  Cubios::GFX_setRenderTarget(renderTargetID);
  if (this->gamePhase == GamePhase::Start)
  {
    Cubios::GFX_drawText(120, 74, 14, 0,
                         Cubios::text_align_t::TEXT_ALIGN_CENTER,
                         kOverlayTextColor, "COIN RUSH");
    Cubios::GFX_drawText(120, 110, 8, 0,
                         Cubios::text_align_t::TEXT_ALIGN_CENTER,
                         kHudTextColor, "COLLECT COINS");
    Cubios::GFX_drawText(120, 140, 8, 0,
                         Cubios::text_align_t::TEXT_ALIGN_CENTER,
                         kHudTextColor, "KEEP TIME ALIVE");
    Cubios::GFX_drawText(120, 170, 8, 0,
                         Cubios::text_align_t::TEXT_ALIGN_CENTER,
                         kHudTextColor, "AVOID RED TILES");
    Cubios::GFX_drawText(120, 198, 8, 0,
                         Cubios::text_align_t::TEXT_ALIGN_CENTER,
                         kHudTextColor, "PAT TO START");
  }
  else if (this->gamePhase == GamePhase::GameOver)
  {
    Cubios::GFX_drawText(120, 76, 14, 0,
                         Cubios::text_align_t::TEXT_ALIGN_CENTER,
                         kOverlayTextColor, "TIME UP");
    Cubios::GFX_drawText(120, 112, 8, 0,
                         Cubios::text_align_t::TEXT_ALIGN_CENTER,
                         kHudTextColor, "COINS");
    Cubios::GFX_drawText(120, 140, 12, 0,
                         Cubios::text_align_t::TEXT_ALIGN_CENTER,
                         kCoinInnerColor, scoreText);
    Cubios::GFX_drawText(120, 174, 8, 0,
                         Cubios::text_align_t::TEXT_ALIGN_CENTER,
                         kHudTextColor, "PAT TO RETRY");
  }
}

// Main per-frame update. Either advances the movement animation or, if this
// module owns the player, checks whether a new tilt-driven move should begin.
void TiltGridTest::on_Tick(uint32_t currentTime, uint32_t deltaTime)
{
  if (this->gamePhase != GamePhase::Playing)
  {
    return;
  }

  if (static_cast<int>(this->Module) == static_cast<int>(this->playerModule))
  {
    // Only the module that owns the token is allowed to drain the timer and
    // author movement, then it broadcasts the result to the rest of the cube.
    if (deltaTime >= this->timeRemainingMS)
    {
      this->timeRemainingMS = 0;
      this->gamePhase = GamePhase::GameOver;
      this->isMoving = false;
      this->moveElapsed = 0;
      this->snapRenderToGrid();
      // Update best coin count only if current score is higher
      if (this->score > this->perfMetrics.longestCoinStreak) {
        this->perfMetrics.longestCoinStreak = this->score;
      }
      this->broadcastGameState();
      return;
    }

    this->timeRemainingMS -= deltaTime;
  }

  if (this->isMoving)
  {
    this->moveElapsed += deltaTime;
    const float t =
        clamp01(static_cast<float>(this->moveElapsed) / kMoveAnimMS);

    this->renderX = this->moveFromX + (this->moveToX - this->moveFromX) * t;
    this->renderY = this->moveFromY + (this->moveToY - this->moveFromY) * t;

    if (t >= 1.0f)
    {
      this->isMoving = false;
      this->snapRenderToGrid();
      collectCoinIfNeeded();
      applyHazardPenalty();
      this->broadcastGameState();
    }
    return;
  }

  // Main per-frame update. Only the module that owns the player runs this logic.
  if (static_cast<int>(this->Module) != static_cast<int>(this->playerModule))
  {
    return;
  }

  // No move cooldown: always allow moves. If you want to re-enable cooldown, add a check here.
  tryStartMove(currentTime);
}

// Renders the grid on all three local screens and the player on the screen that
// currently owns it.
void TiltGridTest::on_Render(std::array<Cubios::Screen, 3> &screens)
{
  for (int i = 0; i < 3; ++i)
  {
    const uint8_t renderTargetID = screens[i].ID();
    drawGridScreen(renderTargetID);

    if (this->gamePhase == GamePhase::Playing)
    {
      drawBlockedTile(renderTargetID);
      drawHazard(renderTargetID);
      drawCoin(renderTargetID);
      drawScore(renderTargetID);
      drawTimer(renderTargetID);

      if (static_cast<int>(this->Module) == static_cast<int>(this->playerModule) &&
          renderTargetID == this->playerLocalScreen)
      {
        drawPlayer(renderTargetID);
      }
    }
    else
    {
      drawOverlay(renderTargetID);
    }

    Cubios::GFX_render();
  }
}

// Samples raw accelerometer values on the owner face and smooths them to avoid
// jittery movement.
void TiltGridTest::on_PhysicsTick(const std::array<Cubios::Screen, 3> &)
{
  if (this->gamePhase != GamePhase::Playing)
  {
    return;
  }

  if (static_cast<int>(this->Module) != static_cast<int>(this->playerModule))
  {
    return;
  }

  const int32_t rawX = Cubios::MS_getFaceAccelX(this->playerLocalScreen);
  const int32_t rawY = Cubios::MS_getFaceAccelY(this->playerLocalScreen);

  this->smoothAccelX = this->smoothAccelX * (1.0f - kAccelSmoothAlpha) +
                       static_cast<float>(rawX) * kAccelSmoothAlpha;
  this->smoothAccelY = this->smoothAccelY * (1.0f - kAccelSmoothAlpha) +
                       static_cast<float>(rawY) * kAccelSmoothAlpha;
}

// No timers are used yet, so this callback is intentionally empty.
void TiltGridTest::on_Timer(uint8_t)
{
}

// Patting the module starts the run on the title screen and restarts after game
// over.
void TiltGridTest::on_Pat(uint32_t)
{
  if (this->gamePhase == GamePhase::Playing)
  {
    return;
  }

  resetGame();
}

// Cancels motion on twist events so the player state stays consistent while the
// cube topology changes.
void TiltGridTest::on_Twist(const Cubios::TOPOLOGY_twistInfo_t &)
{
  const bool wasMoving = this->isMoving;
  this->isMoving = false;
  this->moveElapsed = 0;
  this->snapRenderToGrid();
  this->smoothAccelX = 0.0f;
  this->smoothAccelY = 0.0f;

  if (wasMoving &&
      static_cast<int>(this->Module) == static_cast<int>(this->playerModule))
  {
    this->broadcastGameState();
  }
}

// Applies a position update received from another module.
void TiltGridTest::on_Message(uint32_t type, uint8_t *pkt, u32_t size)
{
  if (type != kPlayerPositionMessageType || pkt == nullptr ||
      size < sizeof(GameStatePacket))
  {
    return;
  }

  const GameStatePacket *playerPkt =
      reinterpret_cast<const GameStatePacket *>(pkt);
  // Always update all state from the broadcast, even if this module is the owner
  if (playerPkt->gamePhase > static_cast<uint8_t>(GamePhase::GameOver) ||
      playerPkt->moduleID >= 8 || playerPkt->screenIndex >= 3 ||
      playerPkt->gridX >= kTilesPerScreen ||
      playerPkt->gridY >= kTilesPerScreen || playerPkt->coinScreenID >= 24 ||
      playerPkt->coinX >= kTilesPerScreen ||
      playerPkt->coinY >= kTilesPerScreen ||
      playerPkt->blockedTileCount > TiltGridTest::kMaxBlockedTiles ||
      playerPkt->hazardTileCount > TiltGridTest::kMaxHazardTiles)
  {
    return;
  }

  for (uint8_t i = 0; i < playerPkt->blockedTileCount; ++i)
  {
    if (playerPkt->blockedScreenID[i] >= 24 ||
        playerPkt->blockedX[i] >= kTilesPerScreen ||
        playerPkt->blockedY[i] >= kTilesPerScreen)
    {
      return;
    }
  }

  for (uint8_t i = 0; i < playerPkt->hazardTileCount; ++i)
  {
    if (playerPkt->hazardScreenID[i] >= 24 ||
        playerPkt->hazardX[i] >= kTilesPerScreen ||
        playerPkt->hazardY[i] >= kTilesPerScreen)
    {
      return;
    }
  }

  // Always update all state, even if this module is the owner
  const int previousScreenID = this->currentScreenID;

  this->gamePhase = static_cast<GamePhase>(playerPkt->gamePhase);
  this->playerModule = playerPkt->moduleID;
  this->playerLocalScreen = playerPkt->screenIndex;
  this->currentScreenID = static_cast<int>(this->playerModule) * 3 +
                          static_cast<int>(this->playerLocalScreen);
  this->gridX = static_cast<int>(playerPkt->gridX);
  this->gridY = static_cast<int>(playerPkt->gridY);
  this->coinScreenID = static_cast<int>(playerPkt->coinScreenID);
  this->coinX = static_cast<int>(playerPkt->coinX);
  this->coinY = static_cast<int>(playerPkt->coinY);
  this->blockedTileCount = playerPkt->blockedTileCount;
  for (uint8_t i = 0; i < TiltGridTest::kMaxBlockedTiles; ++i)
  {
    this->blockedScreenIDs[i] = static_cast<int>(playerPkt->blockedScreenID[i]);
    this->blockedXs[i] = static_cast<int>(playerPkt->blockedX[i]);
    this->blockedYs[i] = static_cast<int>(playerPkt->blockedY[i]);
  }
  this->hazardTileCount = playerPkt->hazardTileCount;
  for (uint8_t i = 0; i < TiltGridTest::kMaxHazardTiles; ++i)
  {
    this->hazardScreenIDs[i] = static_cast<int>(playerPkt->hazardScreenID[i]);
    this->hazardXs[i] = static_cast<int>(playerPkt->hazardX[i]);
    this->hazardYs[i] = static_cast<int>(playerPkt->hazardY[i]);
  }
  this->score = playerPkt->score;
  this->timeRemainingMS = playerPkt->timeRemainingMS;
  this->isMoving = false;
  this->moveElapsed = 0;
  this->snapRenderToGrid();

  if (this->currentScreenID != previousScreenID)
  {
    this->smoothAccelX = 0.0f;
    this->smoothAccelY = 0.0f;
  }
}

// External communication is not used by this project yet.
void TiltGridTest::on_ExternalMessage(uint8_t *, u32_t)
{
}

// No explicit shutdown work is needed for this app.
void TiltGridTest::on_Close()
{
}