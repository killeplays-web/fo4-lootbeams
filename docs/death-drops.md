# Enemy weapon drops

Enable **Enemy weapon drops** in MCM or set `bDropEnemyWeapons=1` under `[DeathDrops]`. This experimental option changes inventories. Use a separate save.

Fallout 4 handles the equipped weapon. While the option is enabled, Loot Beams samples nearby living hostiles, up to 24 inventories per quarter second. Each observation expires after 1.5 seconds unless captured by a death event. The plugin also checks equipped weapons at both death notifications and again before processing the corpse one second later.

## Equipped stacks

For three identical rifles with one equipped, Loot Beams can drop two spares in either case.

- If three remain, reserve one for Fallout 4 and drop two.
- If two remain and the equipped flag cleared, the missing copy is already accounted for. Drop both remaining copies.
- If two remain and one is still flagged equipped, keep it and drop one.

Copies are counted per identity across stacks, so one stack of three and a split of one equipped plus two loose are handled the same way.

Each stack is matched by base weapon, active attachments, unique ID when present and quest status. A different legendary or modded copy can drop independently. Quest stacks stay on the corpse. Changed attachments, ambiguous matches, an intervening weapon switch or a recorded inventory transfer of the same weapon prevent splitting. Without a fresh observation, the known or ambiguous equipped base stays reserved. If no exact hand instance can be confirmed, unrelated, unreserved unequipped weapon bases can still be processed.

Hostile bugs and other creature races can carry loose weapons as loot without ever equipping one. They can drop those items even without a hand weapon. Equipped bases, locked stacks, quest items, embedded weapons and non-droppable weapons remain protected. Races carrying human, NPC, super mutant, synth or robot markers do not receive this exception.

## Engine checks

On Fallout 4 AE 1.11.240 the ordinary world-drop path in Actor::DropObject (RVA 0xC797C0) builds a new removal request with an empty stack list. Enemy spares use the actor's virtual RemoveItem with the dropping reason, selected stack index and quantity. The underlying routine (RVA 0x500BA0) reads the index, limits the quantity to the selected stack and copies extra data for partial removals. The plugin re-reads stack indices after each drop and checks inventory counts, returned base form and active attachments. An uncertain result stops processing without retry or replacement. It never deletes nearby weapons.

Look for `reserve one copy`, `one copy already removed`, `uncertain stacks` or `no equipped identity confirmed` in LootBeams.log. Set `iDropImpulse=0` to disable the toss while keeping drops enabled.

The RVA and engine-body notes above are inherited project analysis. This revision checked the pinned CommonLibF4 declarations and layouts, but did not re-disassemble the exact Fallout4.exe 1.11.240 binary: the executable and B21 reference archive were not available in this workspace. The native `DropObject`/`RemoveItem` path is therefore unchanged, and its current runtime behavior is not re-verified by this revision.
