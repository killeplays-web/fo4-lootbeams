// Frame-local ownership keeps resolved references alive only during the task.
struct Sample {
    Key key;
    Tier tier;
    RE::NiPointer<RE::TESObjectREFR> ref;
    RE::NiPointer<RE::NiAVObject> mesh;
    RE::NiPoint3 point;
    float distance, age;
    std::optional<unsigned> group;
    Placed* beam = nullptr;
    Light* light = nullptr;
    bool cloned = false, selected = false;
};

template <class Snapshot>
std::span<Sample> collectSamples(const std::vector<Snapshot>& snaps,
                                 std::array<Sample, maxCandidates>& storage, RE::NiPoint3 eye,
                                 Clock::time_point now) {
    auto player = RE::PlayerCharacter::GetSingleton();
    auto here = player ? player->GetParentCell() : nullptr;
    if (!here) {
        return {};
    }
    std::array<unsigned, std::tuple_size_v<decltype(placed)>> counts{};
    unsigned count = 0, wanted = 0;
    for (const auto& s : snaps) {
        if (count == storage.size()) {
            break;
        }
        auto tier = static_cast<unsigned>(s.rating.tier);
        if (tier < minTier || tier >= styles.size()) {
            continue;
        }
        auto ref = s.handle.get();
        if (!ref || ref->GetFormID() != s.form || ref->IsDeleted() || ref->IsDisabled()) {
            continue;
        }
        auto cell = ref->GetParentCell();
        if (!cell || !cell->IsAttached()) {
            continue;
        }
        if (cell != here &&
            (cell->IsInterior() || here->IsInterior() || cell->worldSpace != here->worldSpace)) {
            continue;
        }
        auto root = ref->Get3D();
        if (!root || !root->parent || !validTransform(root->world)) {
            continue;
        }
        RE::NiPointer<RE::NiAVObject> mesh;
        auto p = weaponAnchor(s.rank.key, *root, *ref, mesh);
        float d = distance(p, eye);
        if (!std::isfinite(d) || d >= range) {
            continue;
        }
        auto& sample = storage[count++];
        sample.key = s.rank.key;
        sample.tier = s.rating.tier;
        sample.ref = std::move(ref);
        sample.mesh = std::move(mesh);
        sample.point = p;
        sample.distance = d;
        sample.age = std::chrono::duration<float>(now - s.dropped).count();
        if (!placedBackend || wanted >= maxBeams) {
            continue;
        }
        auto group = solidProbe ? 5 : modelIndex(tier);
        if (counts[group] < placed[group].size()) {
            ++counts[group];
            ++wanted;
            sample.group = group;
        }
    }
    return {storage.data(), count};
}

template <class Camera>
void updateBeams(std::span<Sample> samples, const FrameIndex& index, Camera& camera, Clock::time_point now,
                 float phase, float dt) {
    // Match existing slots before claiming free ones so priorities can change without a restart.
    for (unsigned group = 0; group < placed.size(); ++group) {
        for (auto& slot : placed[group]) {
            if (!slot.key) {
                continue;
            }
            auto i = index.find(slot.key);
            if (i && samples[*i].group == group) {
                samples[*i].beam = &slot;
            } else {
                offPlaced(slot);
            }
        }
    }
    auto& matrix = camera.world.rotate.entry;
    Vec3 right{matrix[0][0], matrix[0][1], matrix[0][2]};
    unsigned cloned = 0;
    for (auto& sample : samples) {
        auto& ref = *sample.ref;
        auto root = ref.Get3D();
        if (!root || !root->parent) {
            if (sample.beam) {
                offPlaced(*sample.beam);
            }
            continue;
        }
        const auto key = sample.key;
        const auto tier = static_cast<unsigned>(sample.tier);
        const auto time = phase + float(key % 101) * .1f;
        auto recovery = recoveries.find(key);
        bool fallback = false;
        if (sample.group && recovery != recoveries.end()) {
            auto& rec = recovery->second;
            rec.expires = now + std::chrono::seconds(60);
            if (now < rec.retry) continue;
            fallback = rec.fallback;
        }
        if (sample.group && !fallback) {
            auto& group = placed[*sample.group];
            auto slot = sample.beam;
            if (!slot) {
                auto freeSlot = std::find_if(group.begin(), group.end(), [&](auto& b) {
                    return b.ref && !b.key && now >= b.available && b.ref->IsDisabled();
                });
                if (freeSlot == group.end()) {
                    continue;
                }
                slot = &*freeSlot;
            }
            if (!updatePlaced(*slot, key, tier, ref, sample.point, sample.distance, time, sample.age, now)) {
                if (slot->key) {
                    offPlaced(*slot);
                }
                continue;
            }
            bindLate(*slot, *root, ref, sample.mesh.get());
            if (slot->lateBeam && renderCount < renderList.size()) {
                renderList[renderCount++] = slot;
            }
        } else if ((!placedBackend || fallback) && cloned < maxBeams) {
            auto& b = beams[key];
            if (b.tier != tier) {
                detach(b);
                b.tier = tier;
                b.fade = 0;
            }
            sample.cloned =
                place(b, *root, ref, camera.world.translate, right, dt, time, sample.distance, sample.point);
            if (fallback && !sample.cloned) recovery->second.retry = now + std::chrono::seconds(5);
            if (sample.cloned) {
                ++cloned;
            }
        }
    }
    for (auto it = beams.begin(); it != beams.end();) {
        auto i = index.find(it->first);
        if (i && samples[*i].cloned) {
            ++it;
            continue;
        }
        detach(it->second);
        it = beams.erase(it);
    }
}

template <class Camera>
void updateLights(std::span<Sample> samples, const FrameIndex& index, Camera& camera, Clock::time_point now,
                  float dt) {
    const auto limit = lod::lightRange(range, lodPreset);
    const bool enabledLights = maxLights && lightPct > 0.f;
    for (auto& slot : lights) {
        if (!slot.key) {
            continue;
        }
        auto i = index.find(slot.key);
        if (!enabledLights || !i || samples[*i].distance >= limit ||
            (shineCompat && legendaryTier(samples[*i].tier))) {
            off(slot);
        } else {
            samples[*i].light = &slot;
        }
    }
    if (!enabledLights) {
        return;
    }
    LightPlan plan;
    for (unsigned i = 0; i < samples.size(); ++i) {
        auto& s = samples[i];
        if (s.distance >= limit || (shineCompat && legendaryTier(s.tier))) {
            continue;
        }
        plan.add({s.key, s.tier, s.distance, s.light != nullptr, camera.PointInFrustum(s.point, 48.f)}, i,
                 limit);
    }
    auto selected = plan.select(maxLights);
    for (auto entry : selected) {
        samples[entry.index].selected = true;
    }
    unsigned occupied = 0;
    for (auto& s : samples) {
        if (!s.light) {
            continue;
        }
        if (!s.selected && !dim(*s.light, 0.f, dt)) {
            off(*s.light);
        } else {
            ++occupied;
        }
    }
    unsigned activationBudget = std::min(4u, maxLights - std::min(maxLights, occupied)), refreshBudget = 2;
    auto nextFree = lights.begin();
    for (auto entry : selected) {
        auto& s = samples[entry.index];
        auto slot = s.light;
        if (!slot) {
            if (!activationBudget) {
                continue;
            }
            nextFree = std::find_if(nextFree, lights.end(), [&](auto& l) {
                return !l.key && l.ref && now >= l.available && l.ref->IsDisabled();
            });
            if (nextFree == lights.end()) {
                continue;
            }
            slot = &*nextFree++;
        }
        float strength = distanceFade(s.distance, limit * .76f, limit);
        if (dropPulse) {
            strength *= 1.f + .20f * lod::pulse(s.age);
        }
        setLight(*slot, s.key, static_cast<unsigned>(s.tier), *s.ref, s.point, strength, dt, activationBudget,
                 refreshBudget);
    }
}
