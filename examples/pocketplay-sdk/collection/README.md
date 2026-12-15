# Pocket Play SDK 2 collection

A set of five original games and five tools. Each `.ppapp` is an editable Lua file that runs independently on a Pocket Play with SDK 2.

## Install

Copy the individual `.ppapp` files into `/apps/` on microSD and select **Applications** on Home. If that list is already open, press **Select** to refresh it. You can also use the Wi-Fi Transfer page to install each package. **Menu** exits a running package.

The five games each have five missions. Completing a mission unlocks the next one, and the app saves the unlock on the card. Left and Right select unlocked missions from the briefing. During a mission, **Start** returns to the briefing.

## Games

| Game | Missions and controls |
| --- | --- |
| [Signal Vault](games/signal-vault.ppapp) | Navigate first-person 3D mazes, synchronize relay panels, and find the exit before time runs out. Up and Down move. Left and Right turn. A operates the panel in the crosshair. B spends a charge to show the map. Red emitters drain the timer faster nearby. |
| [Orbital Courier](games/orbital-courier.ppapp) | Fly through perspective delivery gates while managing fuel and shields. The D-pad steers. Hold A to boost. Cyan gates mark required deliveries. Collect green fuel and gold shield pods, and dodge red debris. |
| [Trench Salvage](games/trench-salvage.ppapp) | Pick a route through reefs and heat vents, recover every relic, and return to the dock with oxygen left. The D-pad moves. A recovers a relic. B spends oxygen and a sonar charge to reveal the remaining relics. |
| [Switchyard Dispatch](games/switchyard-dispatch.ppapp) | Route incoming trains to color-coded depots. Up and Down select a switch. A toggles it, B dispatches the waiting train, and holding Right speeds up the clock. The upper branch reaches amber. On the lower branch, the second switch chooses mint or blue. |
| [Gridfall Colony](games/gridfall-colony.ppapp) | Keep the colony fed and powered through storms while building enough shelters. Up and Down pick a project. A queues it, B removes the last choice, and Right ends the day. Spend each day’s two project slots carefully. |

## Apps

| App | Capabilities |
| --- | --- |
| [Circuit Bench](apps/circuit-bench.ppapp) | Ideal voltage divider, RC cutoff and time constant, Ohm’s law and power, and LED series resistor calculations. A changes modes. Up and Down select a field. Left and Right edit. Hold B to edit by tens. Select saves the current mode and values. |
| [Graph Desk](apps/graph-desk.ppapp) | Plot linear, quadratic, sine, and absolute-value curves. A picks the curve. Up and Down select a coefficient or the X probe. Left and Right edit. Hold B with Up or Down to zoom. Select saves your curve settings. |
| [Mission Timers](apps/mission-timers.ppapp) | Run four independent timers with pause, resume, reset, audible alerts, and saved duration presets. Start opens or closes a wireless link on firmware with `app.net`. Send `1` through `4` to toggle a timer, or `?` to read the selected timer’s state. Timers run while the app is open. |
| [Project Ledger](apps/project-ledger.ppapp) | Record debits and credits in four project categories. Left and Right edit the amount, and holding B makes quarter-unit adjustments. A records a debit. Tap B to record a credit. Start opens the session history with an option to undo the most recent entry. Select saves the category balances. |
| [Tempo Forge](apps/tempo-forge.ppapp) | Edit 16-step patterns with three programmable pitch tracks, a quarter-note pulse, four banks, and live tempo and key changes. A toggles a step. Tap B to switch banks. Hold B and use the D-pad to change tempo and key. Start plays or pauses. Select saves the active bank. Playback plays one tone at a time. |

In this v1.1.0 release, Mission Timers supports local controls and App Link. Press **Start** to open the link and display its code. Earlier SDK 2 builds without App Link support local timers. [SDK documentation](../../../docs/APP_SDK.md#sdk-2-app-link)
