# Code Features

## Core Gameplay
- **Physical Tilt Controls:** Reads accelerometer data to move the player token in response to cube tilting.
- **2x2 Grid Per Face:** Each WOWCube face is a 2x2 grid, and the player moves within and across faces.
- **Multi-Screen Navigation:** Seamless movement between the 24 cube faces, with correct edge and orientation handling.
- **Coin Collection:** Coins appear on the grid; collecting them increases score and adds time.
- **Hazards and Blocked Tiles:** Randomly placed obstacles that either block movement or penalize time.
- **Adaptive Difficulty:** The number and placement of hazards/blocked tiles increase as the player’s score and skill level rise.
- **Game Timer:** Countdown timer with time bonuses for collecting coins; game ends when time runs out.
- **Game Over and Restart:** Detects end of run and allows instant restart by patting the cube.

## Visuals & Rendering
- **Color-Coded Graphics:** Distinct colors for player, coins, hazards, blocked tiles, and HUD.
- **Animated Movement:** Smooth transitions for player movement and screen changes.
- **HUD Display:** Shows current score, time remaining, and best stats on every face.
- **Overlay Screens:** Title, instructions, and game over overlays.

## State Management & Synchronization
- **Game State Broadcast:** Synchronizes player position, obstacles, and game state across all cube modules.
- **Packet Handling:** Uses custom packets to keep all faces in sync.

## Performance Metrics & Analytics
- **Score Tracking:** Tracks coins collected, best streak, and more.
- **Move and Coin Timing:** Fastest/slowest/average move and coin collection times.
- **Survival Time:** Tracks longest and current survival times.
- **Hazard/Blocked Tile Encounters:** Counts and tracks interactions with obstacles.
- **Screen Visit Tracking:** Monitors which screens have been visited.
- **Combo Chains and Perfect Runs:** Tracks streaks and flawless runs.
- **Idle Time and Retry Count:** Monitors inactivity and restarts.

## Adaptive & Dynamic Systems
- **Skill Level Adjustment:** Modifies difficulty based on player performance.
- **Dynamic Obstacle Placement:** Ensures fair and challenging placement of coins, hazards, and blocked tiles.

## Technical/Debug Features
- **Constants for Tuning:** All gameplay and rendering parameters are easily adjustable.
- **Helper Functions:** For math, randomization, and formatting.
- **Safety Checks:** Ensures player never spawns on a hazard or blocked tile.

## Extensibility
- **Modular Design:** Easy to add new features, obstacles, or metrics.
- **PerformanceMetrics Struct:** Centralized tracking for all stats, easy to expand.
# Advanced Performance Metrics

- **Average Coin Collection Time:** Tracks the average time to collect a coin per run and across all runs.
- **Average Move Time:** Tracks the average time between moves.
- **Number of Perfect Runs:** Counts runs where no hazards were hit or no time was lost.
- **Longest Survival Time:** Tracks the longest time survived in a single run.
- **Hazard Avoidance Rate:** Ratio of hazards avoided vs. encountered.
- **Blocked Tile Encounters:** Counts how many times the player tried to move into a blocked tile.
- **Screen Coverage:** Tracks how many unique screens the player visited in a run.
- **Combo Chains:** Tracks the longest streak of coins collected without hitting a hazard.
- **Idle Time:** Tracks how long the player stays idle (no moves) during a run.
- **Retry Count:** How many times the player restarts the game in a session.

# Technical/Debug Metrics

- **Frame Rate (FPS):** Monitors and logs the frame rate for performance bottlenecks.
- **Memory Usage:** Tracks memory usage if the SDK allows.
- **Input Lag:** Measures the delay between tilt input and movement.

# User-Facing Features

- **Session Summary:** Shows a summary of key stats at the end of each run (coins, time, hazards, bests).
- **Achievements/Badges:** Awards badges for milestones (e.g., 10 coins in a run, 5 perfect runs).
- **Leaderboard Integration:** If possible, allows uploading best scores to an online leaderboard.
# Technical Details

- **Platform:** WOWCube Entertainment System
- **Language:** C++ (WOWCube SDK)
- **Project Structure:**
	- `src/` — Game source code (main logic, headers)
	- `assets/` — Images and sounds used in the game
	- `binary/` — Compiled CUB and WASM files for deployment
	- `wowcubeapp-build.json` — Build configuration for the WOWCube SDK

# Gameplay Details

- **Grid Layout:** Each face of the cube is a 2x2 grid, and the cube has 24 faces.
- **Player Movement:** Controlled by tilting the cube; only one axis (X or Y) is used per move.
- **Obstacles:** Blocked tiles (impassable), hazard tiles (cost time), both increase with score.
- **Coins:** Collect to increase score and add time; always one coin active at a time.
- **Timer:** Game starts with 120 seconds; collecting coins adds 4 seconds (up to a max).
- **Game Over:** When time runs out or player is stuck.
- **Restart:** Pat the cube to restart instantly.

# Adaptive Difficulty

- The number of hazards and blocked tiles increases as your score and skill level rise.
- Skill level is tracked and influences difficulty dynamically.

# Performance Metrics Tracked

- Total coins collected
- Longest coin streak (best run)
- Fastest/slowest coin collection time
- Fastest/slowest move time
- Total moves, screens visited, hazards hit, and more

# Visuals & Feedback

- Color-coded elements for player, coins, hazards, and blocked tiles
- HUD displays score, time, and best stats
- Animations for movement and transitions

# How to Build & Run

1. Open the project in the WOWCube SDK or compatible environment.
2. Use the provided build tasks or scripts to compile and deploy to the emulator or device.
3. Controls: Tilt the cube to move, pat to restart.

# Contribution

- Issues and pull requests are welcome!
- Please follow code style and comment guidelines for clarity.
# About Me

Hi! I'm Aidan Lane, a developer passionate about interactive games and creative coding. This repository contains my WOWCube game project, Coin Rush.

- **GitHub:** https://github.com/Aidan328
- **Email:** aidanjlane2001@gmail.com

Feel free to reach out or contribute!

# Game Description: Coin Rush

**Coin Rush** is a fast-paced, skill-based action game designed for the WOWCube platform. Players control a token on a 2x2 grid displayed on each face of the cube, navigating across all 24 screens by physically tilting and rotating the WOWCube. The objective is to collect as many coins as possible before time runs out, while avoiding hazards and blocked tiles that appear dynamically as the game progresses.

## Key Features

- **Physical Tilt Controls:** Move your token by tilting the WOWCube. The dominant tilt axis determines the direction of movement, making gameplay intuitive and engaging.
- **Multi-Screen Navigation:** Seamlessly move across the cube’s 24 screens. Exiting one face transitions your token to the correct position on the adjacent face, preserving orientation and challenge.
- **Collectible Coins:** Gather coins to increase your score and earn time bonuses. Each coin collected immediately spawns a new one in a different location, keeping the action continuous.
- **Hazards and Blocked Tiles:** Avoid hazard tiles that penalize your remaining time and blocked tiles that restrict movement. The number and placement of these obstacles increase as your score rises, providing adaptive difficulty.
- **Dynamic Difficulty:** The game automatically adjusts the number of hazards and blocked tiles based on your score and skill level, ensuring a challenging experience for all players.
- **Performance Metrics:** Internally tracks advanced stats like coins collected, hazards hit, move speed, survival time, and more for potential future leaderboards or analytics.
- **Visual Feedback:** Features clear visual cues for coins, hazards, blocked tiles, and the player token, with color-coded highlights and shadows for depth.
- **HUD and Overlays:** Displays your current score (coins), remaining time, and game phase (start, playing, game over) on each screen for easy tracking.
- **Quick Restart:** Start or restart a run by patting the cube, making it easy to jump back into the action.
- **Synchronized Multiplayer Logic:** The game state is broadcast and synchronized across all modules, ensuring consistent gameplay on every face of the cube.
