// Only cloned legendary mote and halo cards are drawn. No game references,
// shader edits, lights, collision bodies or persistent effects.
namespace burst {
struct Effect {
    std::array<visual::Beam, 8> cards{};
    RE::NiPoint3 origin{};
    float age = 0;
    RE::TESFormID cell = 0;
};
inline std::array<Effect, encounter::maxPrepared> effects{};
inline bool enabled = true;
inline void stop(Effect& effect) {
    for (auto& card : effect.cards) visual::detach(card);
    effect.cell = 0;
}
inline void clear() {
    for (auto& effect : effects) if (effect.cell) stop(effect);
}
inline void start(RE::Actor& actor, RE::PlayerCharacter& player) {
    if (!enabled || !player.GetParentCell()) return;
    auto free = std::find_if(effects.begin(), effects.end(), [](auto& e){return !e.cell;});
    if (free == effects.end()) return;
    auto world = RE::Main::GetWorldRootNode();
    auto source = visual::model(4);
    if (!world || !source) return;
    auto& effect = *free;
    effect.origin = actor.GetPosition();
    effect.age = 0;
    effect.cell = player.GetParentCell()->GetFormID();
    if (!effect.cell) return;
    for (auto& card : effect.cards) {
        card.node = visual::clone(source);
        if (!card.node) { stop(effect); return; }
        card.parent = RE::NiPointer<RE::NiNode>{world};
        card.node->SetAppCulled(true);
        world->AttachChild(card.node.get(), true);
        if (card.node->parent != world) { stop(effect); return; }
    }
}
inline void tick(RE::PlayerCharacter& player, float dt) {
    for (auto& effect : effects) {
        if (!effect.cell) continue;
        auto world = RE::Main::GetWorldRootNode();
        auto camera = RE::Main::WorldRootCamera();
        if (!enabled || !world || !camera || !player.GetParentCell() ||
            player.GetParentCell()->GetFormID() != effect.cell || effect.age >= .8f) {
            stop(effect);
            continue;
        }
        const float t = effect.age;
        effect.age += dt;
        const auto eye = camera->world.translate;
        const auto pos = effect.origin;
        const float a = std::atan2(eye.y-pos.y,eye.x-pos.x);
        const float c = std::cos(a), s = std::sin(a);
        auto local = visual::uprightLocal(world->world, pos, 1.f);
        if (!local) { stop(effect); continue; }
        unsigned group = 0;
        for (auto& card : effect.cards) {
            if (card.node->parent != world) { stop(effect); break; }
            card.node->local = *local;
            card.node->SetAppCulled(false);
            unsigned index = 0;
            for (auto& child : card.node->children) {
                const unsigned k = index++;
                if (!child) continue;
                child->SetAppCulled(k < 2 || k > 5);
                if (k < 2 || k > 5) continue;
                auto& tr = child->local;
                if (k == 2) {
                    // Short warm flash, followed by low expanding dust wisps.
                    const float life = group ? .46f : .15f;
                    child->SetAppCulled(t >= life);
                    if (t >= life) continue;
                    float phase = group * 2.39996323f;
                    float r = group ? 6 + 50*t : 0;
                    tr.translate = {r*std::cos(phase), r*std::sin(phase), group ? 3+14*t : 18.f};
                    tr.scale = group ? .55f + .85f*std::sin(3.14159f*t/life) : 3.6f*(1-t/life);
                    // Halo geometry starts in XY. Turn the flash toward the viewer.
                    if (!group) {
                        tr.rotate.entry[0] = {s,-c,0,0};
                        tr.rotate.entry[1] = {0,0,1,0};
                        tr.rotate.entry[2] = {-c,-s,0,0};
                    }
                } else {
                    const auto mote = encounter::spark(group*3 + k-3, t);
                    tr.translate = {mote.offset.x,mote.offset.y,mote.offset.z};
                    tr.scale = mote.scale;
                    tr.rotate.entry[0] = {s,-c,0,0};
                    tr.rotate.entry[1] = {c,s,0,0};
                    tr.rotate.entry[2] = {0,0,1,0};
                }
            }
            RE::NiUpdateData update{};
            update.camera = camera;
            card.node->Update(update);
            ++group;
        }
    }
}
} // namespace burst
