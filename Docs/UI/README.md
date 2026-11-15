# Interface mockups

The 27 screens of the interface as they were validated, before and while they were built (the technical side is in [`TECHNICAL.md`](../TECHNICAL.md), section "User interface"). They are design mockups, not screenshots of the game: the figures on screen (prices, upkeep, payouts) are placeholders, and some have been tuned since. The explosive charge costs 250 in the game, and the jackhammer's upkeep is a flat fee per mission plus a rate per second of work, not a fee per use. The last fourteen (P1 to P5 and S1 to S9) are the pause menu and the settings page, drawn for the key remapping.

## Interactive version

[`ui-mockups.html`](ui-mockups.html) is the design canvas of the final versions in one self-contained file (1 MB, the fonts are embedded and stored once): the 13 screens below, then the pause menu and the settings page with all their states. The earlier rounds of proposals are not in it. The shop is interactive.

- Online: <https://atomium90.github.io/PlotBuilder/Docs/UI/ui-mockups.html>
- Locally: download the file and open it in a browser. On github.com it is shown as code, not rendered, so use the online address.

## Hub: the PC terminal and the debrief

**Contracts tab.** The board of three offers, the details of the hovered card in a strip under the cards.

![PC terminal, Contracts tab](F01_Contracts.png)

**Tools tab.** Owned, can buy, too expensive, and a consumable with a quantity.

![PC terminal, Tools tab](F02_Tools.png)

**Parcel tab.** The three states of the button.

![PC terminal, Parcel tab](F03_Parcel.png)

**Debrief.** Shown at the hub on return: a waterfall from the base payout to the payout.

![Debrief at the hub](F04_Debrief.png)

## In play: the HUD, the notebook and the exit

**HUD** in the three kinds of map. The mission (on the left): progress ring, notebook reminder, tool label and a warning in the message line. The home (top right): building and painting on, demolition off. The hub (bottom right): belt locked, the PC and the truck.

![HUD in the three maps](F05_HUD.png)

**Controls hint.** In the home, with the build mode group (left); in a mission, with no build group and the notebook key listed (top right); and folded to a small reminder after H (bottom right).

![Controls hint](F06_Hint.png)

**Mission notebook.** The contract on the left page, the live objectives on the right.

![Mission notebook](F07_Notebook.png)

**Mission notebook with 15 pieces.** The furniture list scrolls past five lines.

![Mission notebook with 15 pieces](F08_Notebook15.png)

**Leave the site?** The check shown at the truck when the job is not finished.

![Leave the site](F09_Leave.png)

## Everywhere: the shop, the bag and the focus card

**Shop** with a cart.

![Shop with a cart](F10_Shop.png)

**Bag.**

![Bag](F11_Bag.png)

**Focus card** of the piece or the furniture under the crosshair.

![Focus card in the HUD](F12_FocusCard.png)

**Focus card states.**

![Focus card states](F13_FocusStates.png)

## Pause menu and settings

These are the design the pause menu and the settings page are built from. The first version covers the pause menu and the Controls page; the other screens drawn here (Video, Audio, Game and their cards) are part of the design and are not built yet. The pictures are 2560 x 1440 exports of the boards of the interactive file.

**Pause menu, hub.** A column on the left, the frozen world visible on the right. An entry that does nothing at that place is greyed, with its reason under it (Main menu, Credits).

![Pause menu, hub](P1_Pause_Hub.png)

**Pause menu, home.** Back to the warehouse is live, and the state line says the house is saved when you leave.

![Pause menu, home](P2_Pause_Home.png)

**Pause menu, mission** (the heaviest). The notebook and Back to the warehouse are greyed: the way out of a mission is the truck.

![Pause menu, mission](P3_Pause_Mission.png)

**States of an entry.** Normal, hover, pressed, keyboard focus, disabled with its reason, and the Resume button in the same states.

![States of an entry](P4_Pause_States.png)

**Quit the game?** The three cards: from the hub, from the home (the house is saved first) and from a mission (the demolition in progress is lost and the contract is not paid).

![Quit the game cards](P5_Pause_Quit.png)

**Settings, Controls.** The mouse, then the remappable actions with a primary and an alternate key. A fixed line has a padlock, and a key shared on purpose (Interact and Rotate right) gets a pill instead of a warning. A name too long for its column is cut; the full name is in the side panel.

![Settings, Controls](S1_Controls.png)

**Waiting for a key.** The key being changed shows "Press a key...", the rest of the screen is dimmed, and the side panel says what the key will become.

![Settings, waiting for a key](S2_Controls_Waiting.png)

**Key already used.** The warning is in the side panel, so the list does not move while the player answers: Cancel, or Swap keys (the other action takes the old key).

![Settings, key already used](S3_Controls_Conflict.png)

**End of the list, key refused.** The worst case: the list scrolled to its end, two actions with no key, the widest key names, and a key that cannot be used.

![Settings, key refused](S4_Controls_Refused.png)

**Video, Audio and Game** (not built yet). Video: a drop-down list drawn open, V-Sync hovered, the frame-rate cap with the keyboard focus, the quality preset disabled with its reason. Audio: one slider hovered, one being dragged, one toggle with the focus. Game: Start a new game is the only destructive line, outlined in Danger, and it only opens a confirmation.

![Settings, Video](S5_Video.png)

![Settings, Audio](S6_Audio.png)

![Settings, Game](S7_Game.png)

**Confirmation cards and widget states** (not built yet). The cards have the shape of the "Leave the site?" card, with Cancel on the left. The last board lists the states of every widget used above: normal, hover, pressed, keyboard focus, disabled, and the states of one widget only (dragging, open, typing, waiting, conflict, refused, empty, fixed).

![Settings, confirmation cards](S8_Cards.png)

![Settings, widget states](S9_Widget_states.png)
