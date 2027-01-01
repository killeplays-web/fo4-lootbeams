// Only cloned legendary mote and halo cards are drawn. No game references,
// shared shader edits, lights, collision bodies or persistent effects.
namespace burst {
inline unsigned sizePct = 225, durationMs = 2100;
struct Effect {
    RE::ObjectRefHandle actor;
    float bodyScale = 1;
    std::array<visual::Beam, 8> cards{};
    RE::NiPoint3 origin{};
    float age = 0;
    RE::TESFormID cell = 0;
    RE::TESFormID actorID = 0;
    bool reported = false;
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
    if (free == effects.end()) {
        free = std::max_element(effects.begin(),effects.end(),[](auto& a,auto& b){return a.age < b.age;});
        stop(*free);
    }
    // Attach beside the verified actor in its rendered cell. Do not add
    // effects to the skeleton, or leave an orphan under the world root.
    auto root = actor.Get3D();
    auto parent = root ? root->parent : nullptr;
    auto source = visual::model(4);
    if (!parent || !source) {
        REX::WARN("Loot Midget burst {:08X}: missing scene parent or Tier4 mesh",actor.GetFormID());
        return;
    }
    auto& effect = *free;
    effect.actor = actor.GetHandle();
    effect.bodyScale = encounter::burstBodyScale(actor.refScale);
    effect.age = 0;
    effect.actorID = actor.GetFormID();
    effect.reported = false;
    effect.cell = actor.GetParentCell() ? actor.GetParentCell()->GetFormID() : 0;
    if (!effect.cell) return;
    for (auto& card : effect.cards) {
        card.node = visual::clone(source);
        if (!card.node) {
            REX::WARN("Loot Midget burst {:08X}: clone failed",effect.actorID);
            stop(effect);
            return;
        }
        card.parent = RE::NiPointer<RE::NiNode>{parent};
        card.node->SetAppCulled(true);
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
        auto parent = effect.cards.front().parent.get();
        auto camera = RE::Main::WorldRootCamera();
        if (!enabled || !parent || !player.GetParentCell() ||
            effect.age * 1000.f >= float(durationMs)) {
            stop(effect);
            continue;
        }
        const float t = effect.age * (1000.f * encounter::burstDuration / float(durationMs));
        const float body = effect.bodyScale;
        const float size = body * (float(sizePct) / 225.f);
        auto actor = effect.actor.get();
        auto root = actor ? actor->Get3D() : nullptr;
        if (!actor || actor->IsDeleted() || actor->IsDead(false) || actor->GetFormID() != effect.actorID ||
            !root || root->parent != parent || !actor->GetParentCell() ||
            actor->GetParentCell()->GetFormID() != effect.cell) { stop(effect); continue; }
        effect.origin = root->world.translate;
        effect.origin.z += 62.f * body;
        effect.age += dt;
        if (!camera) continue;
        const auto eye = camera->world.translate;
        const auto pos = effect.origin;
        const auto axes = encounter::billboard({eye.x-pos.x,eye.y-pos.y,eye.z-pos.z});
        auto local = visual::uprightLocal(parent->world, pos, 1.f);
        if (!local || !encounter::finite(axes.toward)) { stop(effect); continue; }
        unsigned group = 0, motes = 0;
        for (auto& card : effect.cards) {
            if (!card.node || card.node->parent != parent) { stop(effect); break; }
            card.node->local = *local;
            if (!effect.reported) card.node->CullNode(false);
            card.node->SetAppCulled(false);
            unsigned index = 0;
            for (auto& child : card.node->children) {
                const unsigned k = index++;
                if (!child) continue;
                child->SetAppCulled(k < 2 || k > 5);
                if (k < 2 || k > 5) continue;
                auto& tr = child->local;
                const auto& r = axes.right;
                const auto& u = axes.up;
                const auto& v = axes.toward;
                tr.rotate.entry[0] = {r.x,r.y,r.z,0};
                if (k == 2) {
                    const float life = group ? .75f : .36f;
                    child->SetAppCulled(t >= life);
                    if (t >= life) continue;
                    const float phase = group * 2.39996323f;
                    const float radius = group ? 11.f + 49.f*t : 0.f;
                    const float lift = group ? 25.f*t-10.f : 0.f;
                    tr.translate = {body*(radius*std::cos(phase)+v.x*4.f),body*(radius*std::sin(phase)+v.y*4.f),body*(lift+v.z*4.f)};
                    tr.scale = size*(group ? 1.45f : 3.2f)*(1.f-t/life);
                    tr.rotate.entry[1] = {-u.x,-u.y,-u.z,0};
                    tr.rotate.entry[2] = {v.x,v.y,v.z,0};
                } else {
                    const auto mote = encounter::spark(group*3 + k-3,t);
                    // Project the expanding ring in camera space so the body
                    // and the container cannot hide the entire opening flash.
                    const float spread = .65f * body;
                    float side = spread*mote.offset.x, high = spread*(mote.offset.y + mote.offset.z);
                    tr.translate = {r.x*side+u.x*high+v.x*(6.f*body),r.y*side+u.y*high+v.y*(6.f*body),
                                    r.z*side+u.z*high+v.z*(6.f*body)};
                    tr.scale = size*mote.scale;
                    tr.rotate.entry[1] = {v.x,v.y,v.z,0};
                    tr.rotate.entry[2] = {u.x,u.y,u.z,0};
                    if (!child->GetAppCulled()) ++motes;
                }
            }
            RE::NiUpdateData update{};
            update.camera = camera;
            card.node->Update(update);
            if (!group && !effect.reported && card.node->children.size() > 3 && card.node->children[3]) {
                auto p = card.node->children[3]->world.translate;
                auto a = actor->GetPosition();
                REX::INFO("Loot Midget burst {:08X}: spark relative to actor ({:.1f},{:.1f},{:.1f}), {}ms, {}%",
                          effect.actorID,p.x-a.x,p.y-a.y,p.z-a.z,durationMs,sizePct);
            }
            ++group;
        }
        if (!effect.cell) continue;
        visual::updateBounds(parent);
        if (!effect.reported) {
            REX::INFO("Loot Midget burst {:08X}: {} groups, {} unculled motes, radius {:.1f}, origin ({:.1f},{:.1f},{:.1f})",
                      effect.actorID,group,motes,effect.cards.front().node->worldBound.fRadius,pos.x,pos.y,pos.z);
            effect.reported = true;
        }
    }
}
} // namespace burst
