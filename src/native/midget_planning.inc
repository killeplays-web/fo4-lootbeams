// Main-thread encounter detection. Spatial queries are throttled; the game thread
// only inspects loaded references and never creates an actor during the scan.
using Spot = encounter::Point;
inline Spot point(RE::NiPoint3 p) { return {p.x,p.y,p.z}; }
inline RE::NiPoint3 position(Spot p) { return {p.x,p.y,p.z}; }
struct Plan { RE::TESFormID id{}; SpawnBase base{}; RE::TESObjectWEAP* weapon{}; unsigned attempt{}; };
inline std::vector<Plan> plans;
inline Clock::time_point nextScan{}, nextScanReport{}, nextCatalogRetry{};
inline bool catalogWarningIssued = false;
inline void clearPlans() { plans.clear(); nextScan = {}; nextScanReport = {}; }
inline std::unordered_set<RE::TESFormID> resetIDs;
inline std::atomic_bool resetsPending{false};
inline void flushResets() {
    if (!resetsPending.exchange(false)) return;
    std::unordered_set<RE::TESFormID> ids;
    {
        std::lock_guard lock(visitedMutex);
        ids.swap(resetIDs);
    }
    std::erase_if(plans, [&](const Plan& plan) { return ids.contains(plan.id); });
    if (debug) REX::INFO("Loot Midget: {} reset NPC references cleared from encounter plans", ids.size());
}
struct EnemyMember { std::string label; unsigned category{}; };
inline std::optional<std::string> enemyLabel(RE::Actor& actor) {
    auto npc = actor.GetNPC();
    if (!npc || actor.IsChild()) return {};
    auto label = robotLabel(*npc);
    if (!label) label = raceLabel(npc->formRace);
    if (!label) return {};
    if (!label->empty()) return label;
    auto data = RE::TESDataHandler::GetSingleton();
    if (!data) return {};
    for (const auto& known : knownFactions) {
        auto faction = data->LookupForm<RE::TESFaction>(known.id, known.plugin);
        if (faction && actor.IsInFaction(faction)) return std::string(known.label);
    }
    return {};
}
inline RE::Actor* encounterActor(RE::TESFormID id, RE::PlayerCharacter& player) {
    if (!id) return nullptr;
    auto ref = RE::TESForm::GetFormByID<RE::TESObjectREFR>(id);
    auto actor = ref ? ref->As<RE::Actor>() : nullptr;
    auto cell = actor ? actor->GetParentCell() : nullptr;
    if (!actor || actor->GetFormID() != id || actor->IsDeleted() || actor->IsDisabled() ||
        actor->IsDead(false) || actor == &player || !cell || !cell->IsAttached() ||
        !sharesSpace(*actor, player)) return nullptr;
    return actor;
}
inline bool initializingMidget(RE::TESFormID id) {
    if (std::any_of(spawns.begin(), spawns.end(), [id](const Spawn& spawn) { return spawn.id == id; })) {
        return true;
    }
    std::lock_guard lock(visitedMutex);
    return unverified.contains(id);
}
inline Plan makePlan(RE::TESFormID id, const std::string& triggerFamily) {
    Plan plan{};
    plan.id = id;
    if (spawnGroups.empty()) return plan;
    // One family is selected uniformly regardless of how many NPC base records it has.
    const auto& family = spawnGroups[randomIndex(static_cast<unsigned>(spawnGroups.size()))];
    if (family.empty()) return plan;
    plan.base = family[randomIndex(static_cast<unsigned>(family.size()))];

    if (lootbeams::midget::supportsRandomWeapon(plan.base.label)) {
        const auto rangedCount = static_cast<unsigned>(rangedWeapons.size());
        const auto meleeCount = static_cast<unsigned>(meleeWeapons.size());
        const auto total = rangedCount + meleeCount;
        if (total) {
            const auto index = randomIndex(total);
            plan.weapon = index < rangedCount ? rangedWeapons[index] : meleeWeapons[index - rangedCount];
        }
    }
    REX::INFO("Loot Midget roll from {}: selected faction {}, NPC {:08X}, random weapon {}",
              triggerFamily, plan.base.label, plan.base.npc->GetFormID(),
              plan.weapon ? plan.weapon->GetFormID() : 0);
    return plan;
}
inline void scanEncounters(RE::PlayerCharacter& player, Clock::time_point now) {
    if (now < nextScan) return;
    nextScan = now + 750ms;
    std::vector<EnemyMember> enemies;
    std::vector<encounter::Member> members;
    enemies.reserve(96);
    members.reserve(96);
    unsigned nearbyReferences = 0;
    if (auto tes = RE::TES::GetSingleton()) {
        tes->ForEachReferenceInRange(player.GetPosition(), encounter::rollRange,
            [&](RE::TESObjectREFR* ref) {
                if (!ref) return RE::BSContainer::ForEachResult::kContinue;
                ++nearbyReferences;
                auto actor = ref->As<RE::Actor>();
                if (!actor || actor == &player || actor->IsDeleted() || actor->IsDisabled() ||
                    actor->IsDead(false) || namedMidget(*actor) || initializingMidget(actor->GetFormID())) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                auto cell = actor->GetParentCell();
                if (!cell || !cell->IsAttached() || !sharesSpace(*actor, player) ||
                    !actor->GetHostileToActor(&player)) return RE::BSContainer::ForEachResult::kContinue;
                auto npc = actor->GetNPC();
                if (!npc || npc->IsUnique() || npc->IsEssential() || npc->IsProtected() ||
                    npc->IsGhost() || npc->IsInvulnerable()) return RE::BSContainer::ForEachResult::kContinue;
                auto label = enemyLabel(*actor);
                if (!label) return RE::BSContainer::ForEachResult::kContinue;
                const auto id = actor->GetFormID();
                if (!id) return RE::BSContainer::ForEachResult::kContinue;
                const auto category = lootbeams::midget::categoryFor(*label);
                enemies.push_back({*label, category});
                members.push_back({id, category, lootbeams::midget::familyKey(*label), point(actor->GetPosition())});
                return RE::BSContainer::ForEachResult::kContinue;
            });
    }
    const auto groups = encounter::clusterMembers(members);
    unsigned eligibleGroups = 0, previouslySeen = 0, wins = 0;
    const auto playerPosition = point(player.GetPosition());
    for (const auto& group : groups) {
        if (group.empty()) continue;
        std::size_t anchorIndex = group.front();
        float nearest = std::numeric_limits<float>::max();
        for (auto index : group) {
            const auto distance = encounter::range(members[index].position, playerPosition);
            if (distance < nearest ||
                (distance == nearest && members[index].id < members[anchorIndex].id)) {
                nearest = distance;
                anchorIndex = index;
            }
        }
        if (nearest > encounter::planRange) continue;
        const auto label = enemies[anchorIndex].label;
        const auto chance = chances[enemies[anchorIndex].category];
        if (!chance || plans.size() >= 32) continue;
        std::vector<RE::TESFormID> ids;
        ids.reserve(group.size());
        bool seen = false;
        bool capacityExceeded = false;
        for (auto index : group) ids.push_back(members[index].id);
        {
            std::lock_guard lock(visitedMutex);
            for (auto id : ids) if (triedActors.contains(id)) { seen = true; break; }
            if (seen) {
                for (auto id : ids) {
                    if (triedActors.size() >= encounter::maxRememberedActors) break;
                    triedActors.insert(id);
                }
            } else if (triedActors.size() + ids.size() > encounter::maxRememberedActors) {
                capacityExceeded = true;
            }
        }
        if (seen) { ++previouslySeen; continue; }
        if (capacityExceeded) {
            if (debug) REX::WARN("Loot Midget: encounter ledger reached its 65,536-reference safety limit");
            continue;
        }
        const bool won = roll(chance);
        {
            std::lock_guard lock(visitedMutex);
            for (auto id : ids) triedActors.insert(id);
        }
        ++eligibleGroups;
        if (debug) {
            REX::INFO("Loot Midget encounter: {} hostiles, family {}, chance {}%, {} (anchor {:08X})",
                      ids.size(), label, chance, won ? "won" : "miss", members[anchorIndex].id);
        }
        if (!won) continue;
        auto plan = makePlan(members[anchorIndex].id, label);
        if (!plan.base.npc) {
            REX::WARN("Loot Midget encounter {:08X}: no NPC template for family {}; no actor spawned",
                      plan.id, label);
            continue;
        }
        plans.push_back(std::move(plan));
        ++wins;
    }
    if (debug && (!nextScanReport.time_since_epoch().count() || now >= nextScanReport)) {
        nextScanReport = now + 10s;
        REX::INFO("Loot Midget scan: {} nearby refs, {} hostile candidates, {} eligible group rolls, "
                  "{} already-seen groups, {} wins, {} queued",
                  nearbyReferences, enemies.size(), eligibleGroups, previouslySeen, wins, plans.size());
    }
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
        std::lock_guard lock(visitedMutex);
        unverified[id] = target;
    }
    spawns.push_back({handle,id,target,spot,plan.base.label,0.f,1.f,{},plan.weapon});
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
                finish(*actor,player,it->weapon);
                burst::start(*actor,player);
            }
        }
        if (failure && actor) discard(*actor,it->id,failure);
        {
            std::lock_guard lock(visitedMutex);
            unverified.erase(it->id);
        }
        it = spawns.erase(it);
    }
}
inline void frame(RE::PlayerCharacter& player, float dt) {
    if (!session) return;
    flushResets();
    tickSpawns(player, dt);
    burst::tick(player, dt);
    if (!enabled) return;
    const auto now = Clock::now();
    if (spawnGroups.empty()) {
        if (now >= nextCatalogRetry) {
            nextCatalogRetry = now + 5s;
            buildSpawnList();
            if (spawnGroups.empty() && !catalogWarningIssued) {
                REX::WARN("Loot Midgets enabled, but no eligible NPC templates are loaded; retrying catalog");
                catalogWarningIssued = true;
            } else if (!spawnGroups.empty()) {
                catalogWarningIssued = false;
                REX::INFO("Loot Midget template catalog ready: {} encounter families", spawnGroups.size());
            }
        }
        return;
    }
    scanEncounters(player, now);
    if (plans.empty() || spawns.size() >= encounter::maxPrepared) return;
    for (auto it = plans.begin(); it != plans.end();) {
        auto anchor = encounterActor(it->id, player);
        if (!anchor) {
            if (debug) REX::INFO("Loot Midget plan {:08X}: encounter anchor unloaded or no longer alive", it->id);
            it = plans.erase(it);
            continue;
        }
        const auto distance = encounter::range(point(anchor->GetPosition()), point(player.GetPosition()));
        if (distance > encounter::planRange) {
            it = plans.erase(it);
            continue;
        }
        if (distance > encounter::prepareRange) { ++it; continue; }
        const auto candidate = encounter::candidate(point(anchor->GetPosition()),
                                                       point(player.GetPosition()), it->attempt++);
        if (auto spot = probe(player, *anchor, candidate, true)) {
            release(player, *anchor, *it, *spot);
            plans.erase(it);
        } else if (it->attempt >= encounter::attempts) {
            REX::INFO("Loot Midget encounter {:08X}: no safe nearby position after {} probes; skipped",
                      it->id, it->attempt);
            plans.erase(it);
        }
        return;
    }
}
