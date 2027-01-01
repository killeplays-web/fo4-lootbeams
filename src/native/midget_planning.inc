// Resolve the event reference and create actors only on the game task thread.
using Spot = encounter::Point;
inline Spot point(RE::NiPoint3 p) { return {p.x,p.y,p.z}; }
inline RE::NiPoint3 position(Spot p) { return {p.x,p.y,p.z}; }

struct Plan {
    RE::TESFormID id{};
    SpawnBase base{};
    RE::TESObjectWEAP* weapon{};
    unsigned attempt{};
    Clock::time_point queuedAt{Clock::now()};
};
inline std::vector<Plan> requested;
inline encounter::TestRollQueue testRolls;
struct HudRetry {
    RE::ObjectRefHandle handle{};
    Clock::time_point due{}, until{};
};
inline HudRetry hudRetry{};
inline void failPlan(RE::TESFormID id, const char* reason) {
    std::lock_guard lock(openedMutex);
    ledger.finish(id,false);
    REX::INFO("Loot Midget {:08X}: {}; retry {}", id,reason,
              ledger.waiting ? "queued for next eligible container" : "already in flight");
}
inline void clearPlans() {
    if (session) for (const auto& plan : requested) failPlan(plan.id,"plan cancelled");
    requested.clear();
    hudTarget = 0;
    testRolls.clear();
    hudRetry = {};
}
inline void queueTest() {
    if (!session || !enabled) {
        REX::WARN("Loot Midget test ignored: enable Loot Midgets first");
        return;
    }
    if (!testRolls.enqueue(8)) {
        REX::WARN("Loot Midget test queue is full (8 pending)");
        return;
    }
    REX::INFO("Loot Midget test queued: next eligible container gets a guaranteed 100% roll ({} pending)",
              testRolls.count);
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
inline Plan makePlan(RE::TESFormID id) {
    Plan plan{};
    plan.id = id;
    if (spawnGroups.empty()) return plan;
    // Choose uniformly by faction/race group first, then uniformly within that group.
    const auto& group = spawnGroups[randomIndex(static_cast<unsigned>(spawnGroups.size()))];
    if (group.empty()) return plan;
    plan.base = group[randomIndex(static_cast<unsigned>(group.size()))];
    if (lootbeams::midget::supportsRandomWeapon(plan.base.label)) {
        const auto rangedCount = static_cast<unsigned>(rangedWeapons.size());
        const auto meleeCount = static_cast<unsigned>(meleeWeapons.size());
        const auto total = rangedCount + meleeCount;
        if (total) {
            const auto index = randomIndex(total);
            plan.weapon = index < rangedCount ? rangedWeapons[index] : meleeWeapons[index-rangedCount];
        }
    }
    return plan;
}
inline void flushResets() {
    if (!resetsPending.exchange(false)) return;
    std::unordered_set<RE::TESFormID> ids;
    {
        std::lock_guard lock(openedMutex);
        ids.swap(resetIDs);
    }
    auto reset = [&](const Plan& p) {
        if (!ids.contains(p.id)) return false;
        failPlan(p.id,"source reset");
        return true;
    };
    std::erase_if(requested,reset);
    if (debug) REX::INFO("Loot Midget: {} reset sources eligible again", ids.size());
}
// Check the source and player separately near location borders. Follow
// parent locations for nested interiors and guard against cyclic mod data.
inline bool protectedLocation(RE::BGSLocation* loc) {
    for (unsigned depth = 0; loc && depth < 16; ++depth, loc = loc->parentLoc) {
        if (encounter::friendlyHub(loc->GetFormID()) ||
            loc->HasKeywordID(0x22611) || loc->HasKeywordID(0x395B) || // settlement, store
            loc->HasKeywordID(0x22612) || loc->HasKeywordID(0x22632)) return true; // inn, bar
        // A workshop marker alone does not mean the player owns this site.
        for (const auto& entry : loc->specialRefs) {
            if (!entry.type || entry.type->GetFormID() != 0x234E9) continue; // WorkshopRefType
            auto bench = RE::TESForm::GetFormByID<RE::TESObjectREFR>(entry.refData.refID);
            auto av = RE::ActorValue::GetSingleton();
            if (bench && av && av->workshopPlayerOwned &&
                bench->GetActorValue(*av->workshopPlayerOwned) > 0.f) return true;
        }
    }
    return false;
}
inline bool suppressedArea(RE::TESObjectREFR& ref, RE::PlayerCharacter& player) {
    if (!avoidFriendlyLocations) return false;
    auto source = ref.GetCurrentLocation();
    auto current = player.GetCurrentLocation();
    if (protectedLocation(source) || (current != source && protectedLocation(current))) return true;
    auto cell = ref.GetParentCell();
    auto location = cell ? cell->GetLocation() : nullptr;
    return location != source && location != current && protectedLocation(location);
}
// False means no roll was consumed and the open HUD target is not ready yet.
inline bool onContainer(RE::TESFormID id, encounter::Trigger trigger) {
    if (!session || !enabled) return true;
    flushResets();
    auto player = RE::PlayerCharacter::GetSingleton();
    auto ref = player ? containerRef(id, *player) : nullptr;
    if (!ref) {
        auto raw = RE::TESForm::GetFormByID<RE::TESObjectREFR>(id);
        if (!raw || raw->IsDeleted()) return true;
        auto base = raw->GetObjectReference();
        return id >= 0xFF000000 || (base && !base->As<RE::TESObjectCONT>());
    }
    auto lock = ref->GetLock();
    const bool isLocked = lock && (lock->flags & static_cast<std::uint8_t>(RE::REFR_LOCK::Flags::kLocked));
    if (!encounter::eligible(trigger, isLocked, lock != nullptr)) return false;
    // Lock change notifications are global, including distant scripted changes.
    if (encounter::range(point(ref->GetPosition()), point(player->GetPosition())) > encounter::prepareRange) return false;
    if (suppressedArea(*ref, *player)) {
        if (debug) REX::INFO("Loot Midget {:08X}: protected location, no roll", id);
        return true;
    }
    auto container = ref->GetObjectReference()->As<RE::TESObjectCONT>();
    const auto model = container->GetModel();
    const auto source = static_cast<unsigned>(midget::sourceFor(model ? model : ""));
    const bool testRoll = testRolls.pending();
    const auto chance = testRolls.chance(chances[source]);
    if (!chance) return true;
    encounter::Outcome result;
    {
        std::lock_guard guard(openedMutex);
        if (ledger.opened.contains(id)) return true;
        if (requested.size() >= 8 || spawnGroups.empty() || !catalogReady) {
            return false;
        }
        // Both triggers consume the very same ID, including misses. A queued
        // test is spent only when this eligible container reaches its roll.
        result = ledger.start(id, chance, roll);
        if (result == encounter::Outcome::ignored) return true;
        if (testRoll) testRolls.consume();
    }
    const bool retry = result == encounter::Outcome::retry;
    const bool won = result != encounter::Outcome::miss;
    if (retry) {
        REX::INFO("Loot Midget {:08X}: claimed retry, no additional roll{}",id,testRoll ? " [TEST merged]" : "");
    } else if (debug || won || testRoll) {
        REX::INFO("Loot Midget {:08X}: {} model {} category {} chance {}% {}{}",
                  id, trigger == encounter::Trigger::quickLoot ? "QuickLoot" : "unlock",
                  model ? model : "", source, chance, won ? "won" : "miss",
                  testRoll ? " [TEST]" : "");
    }
    if (!won) return true;
    auto plan = makePlan(id);
    if (!plan.base.npc) {
        failPlan(id,"no NPC template available");
        return true;
    }
    REX::INFO("Loot Midget source {:08X}: faction {}, NPC {:08X}, weapon {:08X}",
              id, plan.base.label, plan.base.npc->GetFormID(), plan.weapon ? plan.weapon->GetFormID() : 0);
    requested.push_back(std::move(plan));
    return true;
}

// Retry transient lock/cell/catalog states while the SAME prompt stays open.
// All of this runs on the game task, never in the event dispatcher.
inline void tryPrompt(RE::ObjectRefHandle handle, Clock::time_point until) {
    const auto key = handle.get_handle();
    auto ref = handle.get();
    if (ref && onContainer(ref->GetFormID(), encounter::Trigger::quickLoot)) {
        if (hudRetry.handle.get_handle() == key) hudRetry = {};
        return;
    }
    if (hudTarget.load() == key && Clock::now() < until) {
        if (debug && until-Clock::now() > 850ms) REX::INFO("Loot Midget QuickLoot {:08X}: awaiting ready target",key);
        hudRetry = {handle,Clock::now()+75ms,until};
    } else if (debug) {
        REX::INFO("Loot Midget QuickLoot {:08X}: target unavailable, no roll",key);
    }
}
inline void pollPrompt() {
    if (!hudRetry.handle) return;
    if (!enabled || Clock::now() >= hudRetry.until || hudTarget.load() != hudRetry.handle.get_handle()) {
        hudRetry = {};
    } else if (Clock::now() >= hudRetry.due) {
        auto pending = hudRetry;
        hudRetry = {};
        tryPrompt(pending.handle, pending.until);
    }
}

// The cell pick returns a scene node, which can be null for terrain. Use
// HasHit and the engine's normalized hit fraction for the actual result.
inline std::optional<Spot> probe(RE::PlayerCharacter& player, RE::TESObjectREFR& ref, Spot p) {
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
    return encounter::validate(p, point(ref.GetPosition()), point(player.GetPosition()), floor, clearRay, vacant);
}

inline void discard(RE::Actor& actor, RE::TESFormID id, const char* reason) {
    // Only a newly created dynamic reference with the exact recorded ID.
    if (id < 0xFF000000 || actor.GetFormID() != id || actor.IsDeleted() || actor.IsDead(false) ||
        &actor == RE::PlayerCharacter::GetSingleton()) return;
    REX::WARN("Loot Midget {:08X}: removing failed encounter ({})", id, reason);
    labels.erase(id);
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
inline bool release(RE::PlayerCharacter& player, RE::TESObjectREFR& box, const Plan& plan, Spot spot) {
    auto data = RE::TESDataHandler::GetSingleton();
    auto cell = box.GetParentCell();
    if (!data || !cell || !plan.base.npc) return false;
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
    if (!handle) { REX::WARN("Loot Midget {:08X}: creation failed",plan.id); return false; }
    auto ref = handle.get();
    auto actor = ref ? ref->As<RE::Actor>() : nullptr;
    if (!actor || actor->GetFormID() < 0xFF000000) {
        REX::WARN("Loot Midget {:08X}: no owned actor returned", plan.id);
        return false;
    }
    const auto id = actor->GetFormID();
    const auto target = request.target;
    if (request.configuredID != id || actor->IsDisabled() || actor->IsDeleted() ||
        actor->refScale != target || !isolated(*actor)) {
        discard(*actor,id,"pre-3D setup or faction isolation rejected");
        return false;
    }
    {
        std::lock_guard lock(openedMutex);
        unverified[id] = target;
        ledger.placed(plan.id,id);
    }
    // Publish identity before the first frame, even during synchronized animations.
    tagMidget(*actor,plan.base.label);
    spawns.push_back({handle,id,target,spot,plan.base.label,0.f,1.f,{},plan.weapon});
    REX::INFO("Loot Midget {:08X}: released from {:08X}, size {}%, base {:08X}", id,plan.id,target,
              plan.base.npc->GetFormID());
    return true;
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
        } else if (actor->IsDead(false)) {
            // A fast kill completes the roll. No AI setup, resurrection, deletion or retry.
            queueDeath(*actor);
        } else if (!enabled || !sharesSpace(*actor,player) ||
                   encounter::range(point(actor->GetPosition()),point(player.GetPosition())) > encounter::prepareRange) {
            failure = "encounter cancelled";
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
            const auto npc = actor->GetNPC();
            const bool robot = npc && !midget::robotGroup(npc->GetFormID()).empty();
            unsigned budget = 768;
            const char* hidden = !model ? "missing 3D root" :
                                 !model->parent ? "detached 3D root" :
                                 model->GetAppCulled() ? "culled 3D root" :
                                 !(model->fadeAmount > .01f) ? "faded 3D root" :
                                 !(actor->GetAlpha() > .01f) ? "transparent actor" :
                                 !bodyAttached(*model,budget,robot) ? "no visible body mesh" : nullptr;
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
                finish(*actor,player,actor->inSyncAnim ? nullptr : it->weapon);
                spatialCue(0x1C912E, actor->GetPosition(), it->id); // UILegendaryItem
                burst::start(*actor,player);
            }
        }
        if (failure && actor) discard(*actor,it->id,failure);
        {
            std::lock_guard lock(openedMutex);
            unverified.erase(it->id);
            ledger.finish(it->id, failure == nullptr);
            if (failure) REX::INFO("Loot Midget {:08X}: {}; retry {}",it->id,failure,
                ledger.waiting ? "queued for next eligible container" : "already in flight");
        }
        it = spawns.erase(it);
    }
}
inline void frame(RE::PlayerCharacter& player, float dt) {
    if (!session) return;
    flushResets();
    pollPrompt();
    tickSpawns(player,dt);
    burst::tick(player,dt);
    if (!enabled || requested.empty() || spawns.size() >= encounter::maxPrepared) return;

    auto& plan = requested.front();
    auto ref = containerRef(plan.id,player);
    if (!ref || locked(*ref) || suppressedArea(*ref, player) ||
        encounter::range(point(ref->GetPosition()),point(player.GetPosition())) > encounter::prepareRange) {
        failPlan(plan.id,"source unavailable, protected, locked or too far away");
        requested.erase(requested.begin());
        return;
    }
    const auto began = Clock::now();
    const auto box = point(ref->GetPosition()), eye = point(player.GetPosition());
    auto spot = encounter::searchBatch(plan.attempt, [&](unsigned i) {
        return probe(player,*ref,encounter::candidate(box,eye,i));
    }, [&] { return Clock::now()-began >= 850us; });
    if (spot || plan.attempt >= encounter::attempts) {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-plan.queuedAt).count();
        REX::INFO("Loot Midget {:08X}: {} probes in {} ms, safe spot {}", plan.id,plan.attempt,elapsed,bool(spot));
        if (!spot) failPlan(plan.id,"no safe reachable position");
        else if (!release(player,*ref,plan,*spot)) failPlan(plan.id,"creation or setup failed");
        requested.erase(requested.begin());
    }
}
