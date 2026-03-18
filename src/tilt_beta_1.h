#pragma once

#include "AppManager.h"
#include "Gfx.h"
#include "native.h"

#include <array>
#include <stdint.h>

// Main app class. One instance of this class is created by OnInit and then
// driven by the WOWCube runtime callbacks below.
class TiltGridTest : public Cubios::Application {
public:
  // ...existing code...
  // Returns true if currently in a screen transition cooldown
  bool isInScreenTransitionCooldown(uint32_t currentTime) const;
private:
  // --- Performance metrics (internal, not shown to player) ---
  struct PerformanceMetrics {
    uint32_t totalCoinsCollected = 0;
    uint32_t totalHazardsHit = 0;
    uint32_t totalBlockedTilesEncountered = 0;
    uint32_t totalMoves = 0;
    uint32_t totalScreensVisited = 0;
    uint32_t longestCoinStreak = 0;
    uint32_t currentCoinStreak = 0;
    uint32_t fastestCoinTimeMS = 0;
    uint32_t slowestCoinTimeMS = 0;
    uint32_t totalCoinTimeMS = 0;
    uint32_t coinCollectionCount = 0;
    uint32_t longestSurvivalTimeMS = 0;
    uint32_t currentSurvivalTimeMS = 0;
    uint32_t fastestMoveMS = 0;
    uint32_t slowestMoveMS = 0;
    uint32_t totalMoveTimeMS = 0;
    uint32_t moveTimeCount = 0;
    uint32_t escapesFromDanger = 0;
    int lastScreenID = -1;
    uint32_t lastCoinCollectTime = 0;
    uint32_t lastMoveTime = 0;
    // Advanced metrics
    uint32_t totalTimePerScreen[24] = {0};
    uint32_t screenVisitCount[24] = {0};
    uint32_t returnsToPreviousScreen = 0;
    uint32_t nearMisses = 0;
    uint32_t surroundedEscapes = 0;
    uint32_t safeMoves = 0;
    uint32_t riskyMoves = 0;
    uint32_t perfectRuns = 0;
    uint32_t coinComboChains = 0;
    uint32_t idlePeriods = 0;
    uint32_t specialTileTriggers = 0;
    uint32_t completedWithTimeLeft = 0;
    uint32_t completedByTimeout = 0;
    void reset() {
      *this = PerformanceMetrics();
    }
  };
  PerformanceMetrics perfMetrics;
public:
  // Reads accelerometer data and smooths it for movement decisions.
  virtual void
  on_PhysicsTick(const std::array<Cubios::Screen, 3> &screens) override;
  // Reacts to cube twists and cancels any in-progress movement animation.
  virtual void on_Twist(const Cubios::TOPOLOGY_twistInfo_t &twist) override;
  // Receives internal module-to-module messages with the shared player state.
  virtual void on_Message(uint32_t type, uint8_t *pkt, u32_t size) override;
  // Reserved for BLE or host-originated messages.
  virtual void on_ExternalMessage(uint8_t *pkt, u32_t size) override;
  // Draws the 2x2 grid on each local screen and the player on the owner face.
  virtual void on_Render(std::array<Cubios::Screen, 3> &screens) override;
  // Advances animations and starts a new move when tilt input is strong enough.
  virtual void on_Tick(uint32_t currentTime, uint32_t deltaTime) override;
  // Timer callback kept for future gameplay features.
  virtual void on_Timer(uint8_t timerID) override;
  // Starts or restarts a run when the cube is patted.
  virtual void on_Pat(uint32_t count) override;
  // Cleanup hook called when the application is closing.
  virtual void on_Close() override;

private:
  uint32_t lastScreenTransitionTime = 0;
  static constexpr uint32_t kScreenTransitionCooldownMS = 500; // Adjust value as needed
  static constexpr uint8_t kMaxBlockedTiles = 3;
  static constexpr uint8_t kMaxHazardTiles = 3;

  // High-level game mode.
  enum class GamePhase : uint8_t
  {
    Start = 0,
    Playing = 1,
    GameOver = 2
  };

  struct DifficultyConfig
  {
    uint32_t moveCooldownMS;
    uint32_t hazardPenaltyMS;
    uint8_t blockedTileCount;
    uint8_t hazardTileCount;
  };

  // Logical edge of a 2x2 grid cell arrangement.
  enum class Edge : uint8_t
  {
    Top = 0,
    Right = 1,
    Bottom = 2,
    Left = 3
  };

  // Compact packet broadcast between modules to keep the full game state
  // synchronized.
  struct GameStatePacket
  {
    uint8_t gamePhase;
    uint8_t moduleID;
    uint8_t screenIndex;
    uint8_t gridX;
    uint8_t gridY;
    uint8_t coinScreenID;
    uint8_t coinX;
    uint8_t coinY;
    uint8_t blockedTileCount;
    uint8_t blockedScreenID[kMaxBlockedTiles];
    uint8_t blockedX[kMaxBlockedTiles];
    uint8_t blockedY[kMaxBlockedTiles];
    uint8_t hazardTileCount;
    uint8_t hazardScreenID[kMaxHazardTiles];
    uint8_t hazardX[kMaxHazardTiles];
    uint8_t hazardY[kMaxHazardTiles];
    uint16_t score;
    uint32_t timeRemainingMS;
  };

  // Result of looking up which screen and cell we should enter after crossing
  // an edge on the current face.
  struct NeighborDestination
  {
    bool valid = false;
    int screenID = -1;
    int gridX = 0;
    int gridY = 0;
    Edge entryEdge = Edge::Top;
    int entryPos = 0;
  };

private:
  // Converts a global screen id back into module and local screen ownership.
  void syncOwnerFromCurrentScreen();
  // Immediately aligns the rendered player position with the logical grid cell.
  void snapRenderToGrid();
  // Starts a new round from the current module.
  void resetGame();
  // Sends the current player and coin state to the other modules.
  void broadcastGameState() const;
  // Returns the gameplay tuning for the current score (dynamic scaling).
  static DifficultyConfig getDifficultyConfig(uint16_t score);
  // Returns the gameplay tuning for the active run.
  DifficultyConfig getCurrentDifficultyConfig() const;
  // Uses smoothed accelerometer data to decide whether a move should start.
  bool tryStartMove(uint32_t currentTime);
  // Starts an animated move that stays on the same screen.
  bool moveInsideCurrentScreen(int newX, int newY, uint32_t currentTime);
  // Handles stepping across an edge onto a neighboring screen.
  bool moveAcrossScreen(Edge exitEdge, int tilePos, uint32_t currentTime);
  // Resolves screen topology and cell orientation after crossing an edge.
  NeighborDestination resolveNeighborDestination(int screenID, Edge exitEdge,
                                                 int tilePos) const;
  // Maps the local Edge enum to WOWCube topology constants.
  static int getNeighborConstant(Edge edge);
  // Updates collectible and obstacle locations for the current round.
  void placeTargets();
  // Checks for a coin pickup after movement and updates the score.
  bool collectCoinIfNeeded();
  // Applies the hazard penalty when the player lands on the danger tile.
  bool applyHazardPenalty();
  // Returns true when the given cell is blocked.
  bool isBlockedCell(int screenID, int x, int y) const;
  // Returns true when the given cell is a hazard.
  bool isHazardCell(int screenID, int x, int y) const;
  // Draws the background grid for one render target.
  void drawGridScreen(uint8_t renderTargetID) const;
  // Draws the collectible coin if it lives on this render target.
  void drawCoin(uint8_t renderTargetID) const;
  // Draws the blocked tile for one render target.
  void drawBlockedTile(uint8_t renderTargetID) const;
  // Draws the hazard tile for one render target.
  void drawHazard(uint8_t renderTargetID) const;
  // Draws the player token at the interpolated render position.
  void drawPlayer(uint8_t renderTargetID) const;
  // Draws a small score HUD on the screen.
  void drawScore(uint8_t renderTargetID) const;
  // Draws the countdown timer on the screen.
  void drawTimer(uint8_t renderTargetID) const;
  // Draws a full-screen overlay for the start or game-over states.
  void drawOverlay(uint8_t renderTargetID) const;

private:
  // Current phase of the game loop.
  GamePhase gamePhase = GamePhase::Start;
  // Global screen id where the player currently lives.
  int currentScreenID = 0;
  // Logical 2x2 cell position on the current screen.
  int gridX = 0;
  int gridY = 0;
  // Interpolated position used for smooth rendering between cells.
  float renderX = 0.0f;
  float renderY = 0.0f;

  // Module and local screen that currently own the player.
  uint8_t playerModule = 0;
  uint8_t playerLocalScreen = 0;

  // Current collectible location and the number of collected coins.
  int coinScreenID = 1;
  int coinX = 1;
  int coinY = 1;
  uint8_t blockedTileCount = 0;
  std::array<int, kMaxBlockedTiles> blockedScreenIDs{{0, 0, 0}};
  std::array<int, kMaxBlockedTiles> blockedXs{{0, 0, 0}};
  std::array<int, kMaxBlockedTiles> blockedYs{{0, 0, 0}};
  uint8_t hazardTileCount = 0;
  std::array<int, kMaxHazardTiles> hazardScreenIDs{{0, 0, 0}};
  std::array<int, kMaxHazardTiles> hazardXs{{0, 0, 0}};
  std::array<int, kMaxHazardTiles> hazardYs{{0, 0, 0}};
  uint16_t score = 0;
  uint32_t timeRemainingMS = 0;

  // Adaptive difficulty: player skill level (0.0 = base, higher = harder)
  float playerSkillLevel = 0.0f;
  // Low-pass filtered accelerometer values used to choose movement direction.
  float smoothAccelX = 0.0f;
  float smoothAccelY = 0.0f;

  // Animation state for a move that stays within one screen.
  bool isMoving = false;
  uint32_t moveElapsed = 0;
  float moveFromX = 0.0f;
  float moveFromY = 0.0f;
  float moveToX = 0.0f;
  float moveToY = 0.0f;
  // Time of the last completed move, used for cooldown control.
  uint32_t lastMoveTime = 0;

  // --- Slow tile and player status additions ---
  struct PlayerStatus {
    int slowMovesRemaining = 0;
  };
  PlayerStatus playerStatus;

};

extern uint32_t kCoinTimeBonusMS;
