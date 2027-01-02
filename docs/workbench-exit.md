# Workbench exit investigation for Fallout 4 AE 1.11.240

## First recovery test on Steam Deck

Keep the earlier quicksave, affected autosave and both matching F4SE co-saves. Avoid saving over them. Before installing changes, quit Fallout 4 completely, wait for Steam to show Play and relaunch through F4SE. Load the affected save directly. Check movement, look, Pip-Boy, and interaction. If input remains locked, try the earlier save in a separate fresh process. A successful cold load suggests that the lock depended on the previous session. It does not identify the mod.

## What the comparison showed

- The earlier supplied ExamineMenu and v11 use the same high-level Cancel dispatch as v20, v21 and v22. The earlier files are comparison samples. No available log identifies a confirmed working pair and the exact pair loaded during the lock.
- In v20 through v22 the input and Back handlers match across the three versions. On release, Cancel calls onBackButton. Left and StrafeLeft at the top level are separate cases. Back within a weapon unwinds one level. Inventory and ordinary inspection request HideMenu. Featured items leave through Take. Cooking also has a slots-level exit. The rename path consumes Cancel separately and was not used in this incident.
- A delayed Modify could run between Cancel press and release if the slot data arrived during the eight-frame retry window. In v22 the custom frame listeners also relied on later ticks or movie disposal for cleanup. This explains a possible late screen change. It does not establish a persistent gameplay lock.
- In the supplied AE executable, ExamineMenu creates an input layer and sets PlayerControls.blockPlayerInput. The normal close uses queueHide and hiding before the menu leaves the stack. The destructor clears the player input block and releases the menu's layer. Stack removal and destruction are distinct. The SWF cannot guarantee that destruction occurred.
- The earlier LootBeams DLL from 3839e4d (SHA-256 prefix 9b18bf9f90f8e478) and 904fb3be (e116e68eec7ff9e7) differ, but the native menu color code and main loop are unchanged between those commits. LootBeams queries the current item and inventory through ExamineMenu. It does not own the engine's control block.
- The supplied B21 DLL (8ec1f3594d6c1ea9) matches the Test 4 package. LootBeams reads legendary data through that integration. The supplied MWB DLL (41253dd4276fecbb) has player input handling. The reviewed upstream MWB handler monitors weapon buttons. Static checks found no direct workbench close override in those two samples. Runtime interaction, other mods, and different installed builds remain possible.

## Reversible test

Use a separate higher-priority mod override or back up the two existing loose files outside Data. The test package contains Data/Interface/ExamineMenu.swf and Data/F4SE/Plugins/LootBeams.dll. Leave all INIs, plugins, scripts, other SWFs and saves in place. Restore the previous two files or disable the override to roll back.

1. Set bDebugLog=1 under [Main] in Data/F4SE/Plugins/LootBeams.ini. An existing value in Data/MCM/Settings/LootBeams.ini takes precedence. Record the previous setting.
2. To isolate the SWF, start with the diagnostic DLL and your existing SWF. Use a separate launch with the same DLL and v23. Keep B21 and MWB unchanged. Confirm which loose files win in the mod manager. Fully restart between tests.
3. On the same disposable pre-bench save, try opening and leaving without editing, browsing and backing out of the slot list, canceling a mod confirmation, applying a mod then returning, and a quick Modify followed by Back. Test normal and rapid Back separately. After the menu disappears, wait three seconds without opening another menu. Test both sticks, interaction and Pip-Boy. Do not save during the test.
4. Copy LootBeams.log before the next launch. Under the default Steam Deck prefix it is in steamapps/compatdata/377160/pfx/drive_c/users/steamuser/Documents/My Games/Fallout4/F4SE/. Keep the full log and note the action that triggered the lock. Restore the previous logging setting when done.

## Reading WorkbenchExit

The diagnostic DLL samples on the game thread. It does not alter control flags, inject input, clear other menus' focus or force a second close. Brief transitions may fall between samples.

- baseline records the first eligible sample after reset. open and state report observed menu transitions. still-closing indicates that a close flag stayed set for at least two seconds without another observed state change.
- off-stack, follow-up and settled sample the disappearance and approximately 250 ms and two seconds later. settled is a timer label, not a successful recovery check. A new menu opening cancels pending samples.
- If the game is frozen and blockPlayerInput is still 1 after closing, investigate native menu lifetime and other writers to that flag. Compare menuMode, confirm, textCount, ignoreKBM and both input masks to a working sample in the same context. A nonzero menuMode can belong to another menu.
- menuLayer=-1 means the sampler saw no layer on a stacked ExamineMenu. This alone cannot prove that the layer was destroyed. If controls remain frozen with normal samples, check other input handlers, active input contexts and furniture exit state.
- A missing line can reflect interrupted ticks, loading, disabled logging or a missed transition. Never force-enable all layers or reset quests based on a single line.

## Scope of v23

The patch cancels a pending Modify as soon as Cancel is delivered, preserves the release dispatch, and removes the two custom frame listeners before HideMenu and on stage removal. Detached movies no longer assign focus in ProcessUserEvent. The native build skips ExamineMenu inventory reads while queueHide or hiding is set. Existing layout, effect rendering, game confirmation and rename logic are retained.

The bytecode checker and simulated input tests exercised dispatch, nested Back, featured Take, cooking, text cancellation, detached menus and re-entry. The native trace was checked with simulated menu state transitions. Verification on a running Steam Deck is still required.
