# Enemy weapon drops

Enable **Enemy weapon drops** in MCM or set `bDropEnemyWeapons=1` under `[DeathDrops]`. This experimental option changes inventories. Use a separate save.

Fallout 4 handles the equipped weapon. Loot Beams records equipped weapon base IDs during both death notifications and again before selecting spares one second later. If the equip flag disappears, the recorded base stays reserved. Other copies with the same base stay on the body because stack indices can change. If the plugin cannot identify a hand weapon, it skips that corpse. Check the log for `reserved` and `hand weapon unknown`.

Eligible spare weapons use the actor's native `DropObject` with the selected stack index and instance data. Quest protection is checked per stack. The plugin verifies the inventory count, base form and active attachments after each drop and stops on an uncertain result. Existing corpses are skipped. No nearby weapon is deleted.

Set `iDropImpulse=0` to disable the toss while keeping drops enabled.
