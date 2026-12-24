# Enemy weapon drops

Enable **Enemy weapon drops** in MCM or set `bDropEnemyWeapons=1` under `[DeathDrops]`. This experimental option changes inventories. Use a separate save.

After a nearby hostile actor dies, the plugin waits one second for normal death handling. It asks the engine to drop eligible weapon stacks still on the body. Armor, ammo, and quest-protected weapons stay on the corpse. Existing corpses are skipped.

Each candidate is selected as an individual inventory stack. Quest protection is checked per stack, so a quest-bound copy does not hide a separate ordinary copy of the same weapon. Drops use the actor's native `DropObject` path with the selected stack ID and instance data; this is important for equipped weapons because the engine owns unequipping and hand-state cleanup. The plugin checks the inventory count, base form, and active attachments after each operation. Any uncertain result stops processing that corpse; it never spawns a replacement or retries a possibly completed drop.

Custom names, condition, scripted effects, and equipped-stack cleanup still require in-game verification on the supported runtime. The native engine path reduces the duplication risk but cannot be considered gameplay-proven from source review alone.

Set `iDropImpulse=0` to disable the toss while keeping drops enabled.
