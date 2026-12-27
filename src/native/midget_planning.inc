// Main-thread work only. Until looting, plans contain data and no live actors.
using Spot = encounter::Point;
inline Spot point(RE::NiPoint3 p) { return {p.x,p.y,p.z}; }
inline RE::NiPoint3 position(Spot p) { return {p.x,p.y,p.z}; }

struct Plan {
    RE::TESFormID id{};
    SpawnBase base{};
    std::optional<Spot> spot;
    unsigned attempt{};
    bool prepared{};
};
inline std::vector<Plan> plans;
inline std::vector<Plan> requested;
inline std::vector<RE::TESFormID> nearby;
inline Clock::time_point nextSurvey{};
inline Spot surveyedAt{};
inline RE::TESFormID surveyCell{};
inline unsigned turn = 0;
inline Clock::time_point nextSeed{};
inline void clearPlans() {
    plans.clear();
    requested.clear();
    nearby.clear();
    surveyCell = 0;
    nextSurvey = {};
    turn = 0;
}
inline RE::TESObjectREFR* containerRef(RE::TESFormID id, RE::PlayerCharacter& player) {
    if (!id || id >= 0xFF000000) return nullptr;
    auto ref = RE::TESForm::GetFormByID<RE::TESObjectREFR>(id);
    if (!ref || ref->IsDeleted() || ref->IsDisabled() || !sharesSpace(*ref, player) ||
        !ref->GetParentCell()->IsAttached()) return nullptr;
    auto base = ref->GetObjectReference();
    return base && base->As<RE::TESObjectCONT>() ? ref : nullptr;
}
inline bool locked(RE::TESObjectREFR& ref) {
    auto lock = ref.GetLock();
    return lock && (lock->flags & static_cast<std::uint8_t>(RE::REFR_LOCK::Flags::kLocked));
}
inline bool decide(RE::TESObjectREFR& ref, bool take) {
    auto container = ref.GetObjectReference()->As<RE::TESObjectCONT>();
    if (!take) {
        std::lock_guard lock(openedMutex);
        if (ledger.opened.contains(ref.GetFormID())) return false;
        auto old = ledger.rolls.find(ref.GetFormID());
        if (old != ledger.rolls.end() && !old->second) return false;
    }
    const auto model = container->GetModel();
    const auto source = static_cast<unsigned>(midget::sourceFor(model ? model : ""));
    const auto id = ref.GetFormID();
    const auto chance = chances[source];
    bool fresh, won;
    {
        std::lock_guard lock(openedMutex);
        if (!chance || ledger.opened.contains(id)) return false;
        fresh = !ledger.rolls.contains(id);
        won = take ? ledger.consume(id, chance, roll) : ledger.prepare(id, chance, roll);
    }
    if (debug && (fresh || take)) {
        REX::INFO("Loot Midget container {:08X}: {} model {}, source {}, {}",
                  id, take ? "loot" : "pre-roll", model ? model : "", source, won ? "won" : "miss");
    }
    return won;
}
inline Plan makePlan(RE::TESFormID id) {
    Plan plan{};
    plan.id = id;
    // A stable choice within a session, including re-entry after unloading.
    const auto& group = spawnGroups[(std::uint64_t(id)*2654435761u) % spawnGroups.size()];
    plan.base = group[((id ^ (id >> 16))*2246822519u) % group.size()];
    return plan;
}
inline void survey(RE::PlayerCharacter& player, Clock::time_point now) {
    const auto here = point(player.GetPosition());
    const auto cell = player.GetParentCell()->GetFormID();
    if (now < nextSurvey && cell == surveyCell) return;
    nextSurvey = now + 500ms;
    // Seed on cell changes and movement. No per-frame walk of world references.
    if (cell != surveyCell || encounter::range(surveyedAt,here) > 192.f || now >= nextSeed) {
        nextSeed = now + 8s;
        surveyCell = cell;
        surveyedAt = here;
        nearby.clear();
        if (auto tes = RE::TES::GetSingleton()) {
            tes->ForEachReferenceInRange(player.GetPosition(), encounter::rollRange,
                [](RE::TESObjectREFR* ref) {
                    if (ref && ref->GetFormID() < 0xFF000000) {
                        auto obj = ref->GetObjectReference();
                        if (obj && obj->As<RE::TESObjectCONT>()) nearby.push_back(ref->GetFormID());
                    }
                    return RE::BSContainer::ForEachResult::kContinue;
                });
        }
    }
    std::erase_if(plans, [&](const Plan& plan) {
        auto ref = containerRef(plan.id, player);
        return !ref || encounter::range(point(ref->GetPosition()),here) > encounter::planRange;
    });
    for (auto& plan : plans) {
        auto ref = containerRef(plan.id, player);
        if (!ref || encounter::range(point(ref->GetPosition()),here) > encounter::prepareRange) {
            plan.prepared = false;
            plan.base = {};
        }
    }
    if (spawnGroups.empty()) return;
    unsigned prepared = 0;
    for (const auto& plan : plans) if (plan.prepared) ++prepared;
    for (auto id : nearby) {
        auto ref = containerRef(id, player);
        if (!ref) continue;
        auto d = encounter::range(point(ref->GetPosition()),here);
        if (d > encounter::rollRange || !decide(*ref,false) || d > encounter::planRange) continue;
        auto it = std::find_if(plans.begin(), plans.end(), [id](auto& plan){return plan.id == id;});
        if (it == plans.end()) {
            if (plans.size() >= 64) continue;
            plans.emplace_back();
            it = plans.end()-1;
            it->id = id;
        }
        if (d <= encounter::prepareRange && !it->prepared && prepared < encounter::maxPrepared) {
            it->base = makePlan(id).base;
            it->prepared = true;
            ++prepared;
            if (burst::enabled) (void)visual::model(4);
        }
    }
}
inline void flushResets() {
    if (!resetsPending.exchange(false)) return;
    std::unordered_set<RE::TESFormID> ids;
    {
        std::lock_guard lock(openedMutex);
        ids.swap(resetIDs);
    }
    auto reset = [&](const Plan& p){return ids.contains(p.id);};
    std::erase_if(plans,reset);
    std::erase_if(requested,reset);
    nextSurvey = {};
    surveyCell = 0;
    if (debug) REX::INFO("Loot Midget: {} reset sources eligible again", ids.size());
}
inline void onContainer(RE::TESFormID id) {
    flushResets();
    if (!session || !enabled || spawnGroups.empty()) return;
    auto player = RE::PlayerCharacter::GetSingleton();
    auto ref = player ? containerRef(id,*player) : nullptr;
    if (!ref || locked(*ref) || encounter::range(point(ref->GetPosition()),point(player->GetPosition())) >
        encounter::prepareRange || !decide(*ref,true)) return;
    auto plan = makePlan(id);
    auto it = std::find_if(plans.begin(), plans.end(), [id](auto& p){return p.id == id;});
    if (it != plans.end()) {
        if (it->prepared) plan.base = it->base;
        plan.spot = it->spot;
        plans.erase(it);
    }
    if (requested.size() < 8) requested.push_back(std::move(plan));
    else REX::WARN("Loot Midget {:08X}: queue full, skipping encounter", id);
}

// The cell pick returns a scene node, which can be null for terrain. Use
// HasHit and the engine's normalized hit fraction for the actual result.
inline std::optional<Spot> probe(RE::PlayerCharacter& player, RE::TESObjectREFR& ref, Spot p, bool final) {
    auto cell = ref.GetParentCell();
    if (!cell || !cell->IsAttached() || !encounter::finite(p)) return {};
    if (cell->IsExterior() && (std::floor(p.x/4096.f) != cell->GetDataX() ||
                               std::floor(p.y/4096.f) != cell->GetDataY())) return {};
    auto floor = [cell](Spot a, Spot b) -> std::optional<float> {
        RE::bhkPickData ray;
        ray.SetStartEnd(position(a), position(b));
        ray.castQuery.m_filterData.m_collisionFilterInfo = static_cast<std::uint32_t>(RE::COL_LAYER::kPathingPick);
        (void)cell->Pick(ray);
        if (ray.pickFailed || !ray.HasHit()) return {};
        const float f = ray.GetHitFraction();
        if (!(f >= 0.f && f <= 1.f) || !(ray.result.normal[2] >= .75f)) return {};
        const auto layer = ray.result.hitBodyInfo.shapeCollisionFilterInfo.val().GetCollisionLayer();
        if (layer != RE::COL_LAYER::kStatic && layer != RE::COL_LAYER::kGround &&
            layer != RE::COL_LAYER::kTerrain && layer != RE::COL_LAYER::kStairHelper &&
            layer != RE::COL_LAYER::kCollisionBox && layer != RE::COL_LAYER::kAnimStatic) return {};
        return a.z + (b.z-a.z)*f;
    };
    auto clearRay = [cell](Spot a, Spot b) {
        RE::bhkPickData ray;
        ray.SetStartEnd(position(a), position(b));
        ray.castQuery.m_filterData.m_collisionFilterInfo = static_cast<std::uint32_t>(RE::COL_LAYER::kCharController);
        (void)cell->Pick(ray);
        return !ray.pickFailed && !ray.HasHit();
    };
    auto vacant = [&](Spot candidate) {
        auto processes = RE::ProcessLists::GetSingleton();
        if (!processes) return false;
        for (auto handle : processes->highActorHandles) {
            auto other = handle.get();
            if (!other || other->IsDisabled() || other->IsDeleted() || !sharesSpace(*other, player)) continue;
            auto q = point(other->GetPosition());
            if (std::abs(q.z-candidate.z)<120 && std::hypot(q.x-candidate.x,q.y-candidate.y)<72) return false;
        }
        for (const auto& spawn : spawns) {
            if (encounter::range(spawn.spot,candidate)<80) return false;
        }
        return true;
    };
    return encounter::validate(p, point(ref.GetPosition()), point(player.GetPosition()), final, floor, clearRay, vacant);
}

inline void discard(RE::Actor& actor, RE::TESFormID id, const char* reason) {
    // Only a newly created dynamic reference with the exact recorded ID.
    if (id < 0xFF000000 || actor.GetFormID() != id || actor.IsDeleted() ||
        &actor == RE::PlayerCharacter::GetSingleton()) return;
    REX::WARN("Loot Midget {:08X}: removing failed encounter ({})", id, reason);
    midgetHandles.erase(id);
    pitchedVoiceSoundIDs.erase(id);
    if (!actor.IsDisabled()) actor.Disable();
    actor.SetDelete(true);
}
// AE 1.11.240 calls this synchronously after setting up the reference and
// before attaching its 3D. Let the engine initialize the actor once. Calling
// Enable on a disabled actor here would replace its AI process.
struct SpawnRequest final : RE::NEW_REFR_DATA {
    RE::TESFormID configuredID{};
    unsigned target{};

    void HandlePre3D(RE::TESObjectREFR* ref) override {
        auto actor = ref ? ref->As<RE::Actor>() : nullptr;
        if (!actor || !actor->IsCreated() || actor == RE::PlayerCharacter::GetSingleton()) return;
        target = sizePercent == 100 ? static_cast<unsigned>(actor->refScale) : sizePercent;
        if (!actor->IsDead(false) && !RE::PowerArmor::ActorInPowerArmor(*actor) &&
            configureBefore3D(*actor,target)) {
            configuredID = actor->GetFormID();
            return;
        }
        // Same setter used by CreateReferenceAtLocation for initiallyDisabled
        // immediately before this callback. Keep a rejected NPC out of play.
        using SetDisabled = void (*)(RE::TESForm*, bool);
        static REL::Relocation<SetDisabled> setDisabled{REL::ID(2193129)};
        setDisabled(actor,true);
    }
};
inline void release(RE::PlayerCharacter& player, RE::TESObjectREFR& box, const Plan& plan, Spot spot) {
    auto data = RE::TESDataHandler::GetSingleton();
    auto cell = box.GetParentCell();
    if (!data || !cell || !plan.base.npc) return;
    SpawnRequest request{};
    request.location = position(spot);
    const auto eye = player.GetPosition();
    request.direction = {0.f,0.f,std::atan2(eye.x-spot.x,eye.y-spot.y)};
    request.object = plan.base.npc;
    request.interior = cell->IsInterior() ? cell : nullptr;
    request.world = cell->IsInterior() ? nullptr : cell->worldSpace;
    // Match the runtime placement path. The engine clears the loading bit
    // on return, after HandlePre3D and cell registration.
    request.clearStillLoadingFlag = true;
    auto handle = data->CreateReferenceAtLocation(request);
    if (!handle) { REX::WARN("Loot Midget {:08X}: creation failed",plan.id); return; }
    auto ref = handle.get();
    auto actor = ref ? ref->As<RE::Actor>() : nullptr;
    if (!actor || actor->GetFormID() < 0xFF000000) {
        REX::WARN("Loot Midget {:08X}: no owned actor returned", plan.id);
        return;
    }
    const auto id = actor->GetFormID();
    const auto target = request.target;
    if (request.configuredID != id || actor->IsDisabled() || actor->IsDeleted() ||
        actor->refScale != target || !isolated(*actor)) {
        discard(*actor,id,"pre-3D setup or faction isolation rejected");
        return;
    }
    {
        std::lock_guard lock(openedMutex);
        unverified[id] = target;
    }
    spawns.push_back({handle,id,target,spot,plan.base.label});
    REX::INFO("Loot Midget {:08X}: released from {:08X}, size {}%, base {:08X}", id,plan.id,target,
              plan.base.npc->GetFormID());
}
inline void reportPending(Spawn& spawn, RE::Actor& actor, const char* reason, bool final) {
    if (!final && spawn.age < spawn.nextReport) return;
    spawn.nextReport = spawn.age + 4.f;
    auto cell = actor.GetParentCell();
    auto process = actor.currentProcess;
    auto root = actor.Get3D();
    REX::INFO("Loot Midget {:08X} at {:.2f}s: {}, flags={:08X} attached={} 3D={} parent={} "
              "culled={} fade={:.3f} process={} high={} middleHigh={} wrongLevel={} movement={} character={}",
              spawn.id,spawn.age,reason,actor.GetFormFlags(),cell && cell->IsAttached(),root != nullptr,
              root && root->parent,root && root->GetAppCulled(),root ? root->fadeAmount : 0.f,
              process != nullptr,process && process->high,process && process->middleHigh,
              bool(actor.inWrongProcessLevel),bool(actor.movementController),
              process && process->middleHigh && process->middleHigh->charController);
}
inline void tickSpawns(RE::PlayerCharacter& player, float dt) {
    for (auto it = spawns.begin(); it != spawns.end();) {
        auto ref = it->handle.get();
        auto actor = ref ? ref->As<RE::Actor>() : nullptr;
        it->age += dt;
        const char* failure = nullptr;
        if (!actor || actor == &player || actor->GetFormID() != it->id || actor->IsDeleted()) {
            // Do not act on a recycled handle.
            failure = "reference lost";
        } else if (!enabled || !sharesSpace(*actor,player) ||
                   encounter::range(point(actor->GetPosition()),point(player.GetPosition())) > encounter::prepareRange) {
            failure = "encounter cancelled";
        } else if (actor->IsDead(false)) {
            failure = "died before initialization";
        } else if (actor->currentProcess && RE::PowerArmor::ActorInPowerArmor(*actor)) {
            failure = "power armor";
        } else if (auto blocker = spawnBlocker(*actor)) {
            it->model = {};
            const bool expired = it->age >= encounter::spawnTimeout;
            reportPending(*it,*actor,blocker,expired);
            if (!expired) { ++it; continue; }
            failure = blocker;
        } else if (actor->refScale != it->scale || !isolated(*actor)) {
            failure = "size or faction isolation changed";
        } else {
            const auto root = reinterpret_cast<std::uintptr_t>(actor->Get3D());
            const auto controller = reinterpret_cast<std::uintptr_t>(
                actor->currentProcess->middleHigh->charController.get());
            if (it->model.bind(root,controller)) {
                // Only the new actor's attached root. Never unhide individual body parts.
                actor->SetAlpha(1.f);
                if (auto av = RE::ActorValue::GetSingleton()) {
                    if (av->aggression) actor->SetBaseActorValue(*av->aggression, 1.f);
                    if (av->confidence) actor->SetBaseActorValue(*av->confidence, 4.f);
                }
            }
            auto model = actor->Get3D();
            unsigned budget = 768;
            const char* hidden = !model ? "missing 3D root" :
                                 !model->parent ? "detached 3D root" :
                                 model->GetAppCulled() ? "culled 3D root" :
                                 !(model->fadeAmount > .01f) ? "faded 3D root" :
                                 !(actor->GetAlpha() > .01f) ? "transparent actor" :
                                 !bodyAttached(*model,budget) ? "no visible skinned mesh" : nullptr;
            const bool hostile = actor->GetHostileToActor(&player);
            it->model.sample(!hidden && hostile,dt);
            auto state = encounter::checkSpawn(!hidden,hostile,it->model.stable,it->age);
            if (state != encounter::SpawnCheck::publish) {
                const char* reason = hidden ? hidden : !hostile ? "not hostile" : "unstable body or controller";
                const bool expired = state != encounter::SpawnCheck::wait;
                reportPending(*it,*actor,reason,expired);
                if (!expired) { ++it; continue; }
                failure = reason;
            } else if (!publishName(*actor,it->label)) failure = "name rejected";
            else {
                finish(*actor,player);
                burst::start(*actor,player);
            }
        }
        if (failure && actor) discard(*actor,it->id,failure);
        {
            std::lock_guard lock(openedMutex);
            unverified.erase(it->id);
        }
        it = spawns.erase(it);
    }
}
inline void frame(RE::PlayerCharacter& player, float dt) {
    if (!session) return;
    flushResets();
    tickSpawns(player,dt);
    burst::tick(player,dt);
    if (!enabled || spawnGroups.empty()) return;
    survey(player,Clock::now());
    // One position per frame, with an interaction always taking priority.
    if (!requested.empty() && spawns.size() < encounter::maxPrepared) {
        auto& plan = requested.front();
        auto ref = containerRef(plan.id, player);
        if (!ref || locked(*ref) ||
            encounter::range(point(ref->GetPosition()),point(player.GetPosition())) > encounter::prepareRange) {
            requested.erase(requested.begin());
            return;
        }
        Spot candidate{};
        if (plan.spot) {
            candidate = *plan.spot;
            plan.spot.reset();
        } else {
            candidate = encounter::candidate(point(ref->GetPosition()),point(player.GetPosition()),plan.attempt++);
        }
        if (auto result = probe(player,*ref,candidate,true)) {
            release(player,*ref,plan,*result);
            requested.erase(requested.begin());
        } else if (plan.attempt >= encounter::attempts) {
            REX::INFO("Loot Midget {:08X}: no safe position, skipping",plan.id);
            requested.erase(requested.begin());
        }
        return;
    }
    for (unsigned n = 0; n < plans.size(); ++n) {
        auto& plan = plans[turn++ % plans.size()];
        if (plan.spot || plan.attempt >= encounter::attempts) continue;
        auto ref = containerRef(plan.id,player);
        if (!ref) continue;
        auto p = encounter::candidate(point(ref->GetPosition()),point(player.GetPosition()),plan.attempt++);
        plan.spot = probe(player,*ref,p,false);
        break;
    }
}
