// Only cloned legendary mote and halo cards are drawn. No game references,
// shared shader edits, lights, collision bodies or persistent effects.
inline bool sharesSpace(const RE::TESObjectREFR&, const RE::TESObjectREFR&);
namespace burst {
inline unsigned sizePct = 225, durationMs = 2100;
struct Effect {
    RE::ObjectRefHandle actor;
    float bodyScale = 1;
    std::array<visual::Beam, 8> cards{};
    visual::Beam anchor;
    RE::NiPoint3 initial{};
    float age = 0;
    RE::TESFormID cell = 0;
    RE::TESFormID actorID = 0;
    unsigned reports = 0;
};
inline std::array<Effect, encounter::maxPrepared> effects{};
inline bool enabled = true;
inline void stop(Effect& effect) {
    for (auto& card : effect.cards) visual::detach(card);
    visual::detach(effect.anchor);
    effect.cell = 0;
}
inline void clear() {
    for (auto& effect : effects) if (effect.cell) stop(effect);
}
inline void start(RE::Actor& actor, RE::PlayerCharacter& player) {
    if (!enabled || !player.GetParentCell()) return;
    auto free = std::find_if(effects.begin(), effects.end(), [](auto& e){return !e.cell;});
    if (free == effects.end()) {
        free = std::max_element(effects.begin(),effects.end(),[](auto& a,auto& b){return a.age < b.age;});
        stop(*free);
    }
    // Follow the actor by handle. A skeleton rebuild or a move to the next
    // exterior cell can change its parent immediately after equipping a gun.
    auto world = RE::Main::GetWorldRootNode();
    auto source = visual::model(4);
    if (!world || !source) {
        REX::WARN("Loot Midget burst {:08X}: missing world root or Tier4 mesh",actor.GetFormID());
        return;
    }
    auto& effect = *free;
    effect.actor = actor.GetHandle();
    effect.bodyScale = encounter::burstBodyScale(actor.refScale);
    effect.age = 0;
    effect.actorID = actor.GetFormID();
    effect.reports = 0;
    effect.cell = actor.GetParentCell() ? actor.GetParentCell()->GetFormID() : 0;
    if (!effect.cell) return;
    effect.anchor.parent = RE::NiPointer<RE::NiNode>{world};
    effect.anchor.node = RE::NiPointer<RE::NiNode>{new RE::NiNode(8)};
    auto parent = effect.anchor.node.get();
    parent->SetAppCulled(true);
    world->AttachChild(parent,true);
    if (parent->parent != world) {
        REX::WARN("Loot Midget burst {:08X}: world attach failed",effect.actorID);
        stop(effect);
        return;
    }
    for (auto& card : effect.cards) {
        card.node = visual::clone(source);
        if (!card.node) {
            REX::WARN("Loot Midget burst {:08X}: clone failed",effect.actorID);
            stop(effect);
            return;
        }
        card.parent = RE::NiPointer<RE::NiNode>{parent};
        card.node->local.rotate.entry[0] = {1,0,0,0};
        card.node->local.rotate.entry[1] = {0,1,0,0};
        card.node->local.rotate.entry[2] = {0,0,1,0};
        card.node->local.translate = {0,0,0};
        card.node->local.scale = 1;
        card.node->CullNode(false);
        parent->AttachChild(card.node.get(), true);
        if (card.node->parent != parent) {
            REX::WARN("Loot Midget burst {:08X}: attach failed",effect.actorID);
            stop(effect);
            return;
        }
    }
}
inline void tick(RE::PlayerCharacter& player, float dt) {
    for (auto& effect : effects) {
        if (!effect.cell) continue;
        auto parent = effect.anchor.node.get();
        auto world = RE::Main::GetWorldRootNode();
        auto actor = effect.actor.get();
        if (!enabled || !world || !parent || parent->parent != world ||
            !actor || actor->GetFormID() != effect.actorID || actor->IsDeleted() ||
            actor->IsDisabled() || actor->IsDead(false) || !sharesSpace(*actor,player) ||
            effect.age * 1000.f >= float(durationMs)) {
            if (debug) REX::INFO("Loot Midget burst {:08X}: stopped after {:.2f}s",effect.actorID,effect.age);
            stop(effect);
            continue;
        }
        const float t = effect.age * (1000.f / float(durationMs));
        effect.age += dt;
        auto camera = RE::Main::WorldRootCamera();
        if (!camera) { parent->SetAppCulled(true); continue; }
        const float body = effect.bodyScale;
        const float spread = encounter::burstFootprint(body);
        const float size = spread * (float(sizePct) / 225.f);
        const auto eye = camera->world.translate;
        auto pos = actor->GetPosition();
        pos.z += 62.f * body;
        const encounter::Point delta{eye.x-pos.x,eye.y-pos.y,eye.z-pos.z};
        const auto axes = encounter::billboard(delta);
        const float depth = encounter::burstDepth(body,encounter::range(delta,{0,0,0}));
        auto local = visual::uprightLocal(world->world,pos,1.f);
        if (!local || !encounter::finite(axes.toward)) { stop(effect); continue; }
        parent->local = *local;
        parent->SetAppCulled(false);
        if (!effect.reports) effect.initial = pos;
        unsigned group = 0, motes = 0;
        for (auto& card : effect.cards) {
            if (!card.node || card.node->parent != parent) { stop(effect); break; }
            card.node->fadeAmount = 1.f;
            card.node->SetAppCulled(false);
            unsigned index = 0;
            for (auto& child : card.node->children) {
                const unsigned k = index++;
                if (!child) continue;
                child->SetAppCulled(k < 2 || k > 5);
                if (k < 2 || k > 5) continue;
                child->fadeAmount = 1.f;
                auto& tr = child->local;
                const auto& r = axes.right;
                const auto& u = axes.up;
                const auto& v = axes.toward;
                tr.rotate.entry[0] = {r.x,r.y,r.z,0};
                auto project = [&](float side,float high) {
                    return RE::NiPoint3{r.x*side+u.x*high+v.x*depth,
                                        r.y*side+u.y*high+v.y*depth,
                                        r.z*side+u.z*high+v.z*depth};
                };
                if (k == 2) {
                    const float pulse = t < .5f ? 2.f*t : 2.f*t-1.f;
                    const float phase = group * 2.39996323f;
                    const float radius = group ? spread*(12.f + 32.f*pulse) : 0.f;
                    tr.translate = project(radius*std::cos(phase),radius*std::sin(phase));
                    tr.scale = size*(group ? 2.8f : 4.5f)*(1.f-pulse);
                    tr.rotate.entry[1] = {-u.x,-u.y,-u.z,0};
                    tr.rotate.entry[2] = {v.x,v.y,v.z,0};
                } else {
                    const auto mote = encounter::spark(group*3 + k-3,t);
                    tr.translate = project(spread*mote.offset.x,spread*mote.offset.y);
                    tr.scale = size*mote.scale;
                    tr.rotate.entry[1] = {v.x,v.y,v.z,0};
                    tr.rotate.entry[2] = {u.x,u.y,u.z,0};
                    if (!child->GetAppCulled()) ++motes;
                }
            }
            ++group;
        }
        if (!effect.cell) continue;
        RE::NiUpdateData update{};
        update.camera = camera;
        parent->Update(update);
        visual::updateBounds(world);
        if (!effect.reports || (debug && ((effect.reports == 1 && t >= .5f) ||
                                          (effect.reports == 2 && t >= .85f)))) {
            const auto p = parent->world.translate;
            const auto a = effect.initial;
            REX::INFO("Loot Midget burst {:08X}: {:.2f}s, {} groups, {} motes, travel {:.1f}, follow error {:.2f}, radius {:.1f}, {}ms, {}%",
                      effect.actorID,t*durationMs*.001f,group,motes,
                      encounter::range({p.x,p.y,p.z},{a.x,a.y,a.z}),
                      encounter::range({p.x,p.y,p.z},{pos.x,pos.y,pos.z}),
                      parent->worldBound.fRadius,durationMs,sizePct);
            ++effect.reports;
        }
    }
}
} // namespace burst
