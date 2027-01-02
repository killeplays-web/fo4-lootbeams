// Read-only bounded CPU snapshot. No GPU mapping or engine buffer writes.
// SEH guard is deliberately isolated in a function with no destructible locals.
inline bool copyAnchorBuffers(RE::BSGeometry* g, std::uint8_t* vertices, std::size_t vbSize,
                              std::uint16_t* indices, std::size_t ibSize, std::uint64_t desc) {
#if defined(_MSC_VER)
    __try {
        auto data = static_cast<RE::BSGraphics::TriShape*>(g->rendererData);
        if (!data || data->vertexDesc.desc != desc) {
            return false;
        }
        auto vb = data->vertexBuffer;
        auto ib = data->indexBuffer;
        if (!vb || !ib || !vb->data || !ib->data || vb->invalidCpuData || ib->invalidCpuData ||
            vb->pendingCopy || ib->pendingCopy || vb->dataOffset != 0 || ib->dataOffset != 0 ||
            vb->dataSize < vbSize || ib->dataSize < ibSize || vb->maxDataSize < vbSize ||
            ib->maxDataSize < ibSize) {
            return false;
        }
        std::memcpy(vertices, vb->data, vbSize);
        std::memcpy(indices, ib->data, ibSize);
        return g->rendererData == data && data->vertexBuffer == vb && data->indexBuffer == ib &&
               !vb->invalidCpuData && !ib->invalidCpuData && !vb->pendingCopy && !ib->pendingCopy;
    } __except (1) {
        return false;
    }
#else
    return false;
#endif
}
inline std::optional<RE::NiPoint3> triangleAnchor(RE::NiAVObject& obj, RE::NiPoint3 target, bool melee) {
    auto tri = obj.IsTriShape();
    if (!tri || tri->skinInstance || !tri->rendererData || !tri->numVertices || !tri->numTriangles ||
        tri->numTriangles > 100000) {
        return {};
    }
    auto desc = tri->vertexDesc;
    using V = RE::BSGraphics::Vertex;
    if (!desc.HasFlag(V::VF_VERTEX) || desc.HasFlag(V::VF_SKINNED)) {
        return {};
    }
    const bool full = desc.HasFlag(V::VF_FULLPREC);
    const unsigned stride = desc.GetSize(), posSize = full ? 12 : 6;
    if (stride < posSize || stride > 64) {
        return {};
    }
    const std::size_t vbSize = std::size_t(stride) * tri->numVertices;
    const std::size_t indexCount = std::size_t(tri->numTriangles) * 3;
    if (vbSize > 4 * 1024 * 1024) {
        return {};
    }
    std::vector<std::uint8_t> bytes(vbSize);
    std::vector<std::uint16_t> indices(indexCount);
    if (!copyAnchorBuffers(tri, bytes.data(), bytes.size(), indices.data(), indices.size() * 2, desc.desc)) {
        return {};
    }
    std::vector<Vec3> vertices;
    vertices.reserve(tri->numVertices);
    for (unsigned i = 0; i < tri->numVertices; ++i) {
        auto src = bytes.data() + std::size_t(i) * stride;
        Vec3 p{};
        if (full) {
            float f[3];
            std::memcpy(f, src, 12);
            p = {f[0], f[1], f[2]};
        } else {
            std::uint16_t h[3];
            std::memcpy(h, src, 6);
            p = {anchoring::halfPosition(h[0]), anchoring::halfPosition(h[1]), anchoring::halfPosition(h[2])};
        }
        // Do not reject vertices against modelBound: some concave/asymmetric
        // weapon meshes have bounds that do not enclose their actual triangles
        // tightly. Validate finite, plausible local coordinates instead.
        constexpr float maxLocalCoordinate = 8192.f;
        if (!finite(p) || std::abs(p.x) > maxLocalCoordinate ||
            std::abs(p.y) > maxLocalCoordinate || std::abs(p.z) > maxLocalCoordinate) {
            return {};
        }
        vertices.push_back(p);
    }
    // For melee tools, modelBound.center can land in empty space for concave
    // or strongly asymmetric geometry. Project the actual surface centroid
    // back onto its triangles. Preserve the established firearm target.
    auto point = melee ? anchoring::meleeSurface(vertices,indices)
                       : anchoring::surfacePoint(vertices,indices,{target.x,target.y,target.z});
    if (!point) {
        return {};
    }
    return RE::NiPoint3{point->x, point->y, point->z};
}

// Included inside lootbeams::visual after center().
struct AnchorState {
    std::uintptr_t rootID = 0, shapeID = 0;
    RE::TESFormID formID = 0;
    std::vector<unsigned> path;
    RE::NiPoint3 local{}, rootLocal{};
    bool valid = false, fallbackValid = false;
    unsigned meleeAttempt = 0;
    bool retryMelee = false;
    Clock::time_point nextMismatch{};
    Clock::time_point last{}, retry{};
};
inline std::unordered_map<Key, AnchorState> weaponAnchors;
inline unsigned anchorLogs = 0, boundAuditLogs = 0;
inline bool meleeProbeAvailable = false;
inline unsigned meleeProbeLogs = 0;
inline bool validTransform(const RE::NiTransform& t) {
    if (!finite({t.translate.x, t.translate.y, t.translate.z}) || !std::isfinite(t.scale) ||
        std::abs(t.scale) < .001f || std::abs(t.scale) > 1000.f) {
        return false;
    }
    for (unsigned i = 0; i < 3; ++i) {
        for (unsigned j = 0; j < 3; ++j) {
            if (!std::isfinite(t.rotate.entry[i][j])) {
                return false;
            }
        }
    }
    return true;
}
inline RE::NiAVObject* resolveAnchor(RE::NiAVObject& root, const std::vector<unsigned>& path) {
    auto obj = &root;
    for (auto ordinal : path) {
        auto node = obj->IsNode();
        if (!node) {
            return nullptr;
        }
        RE::NiAVObject* next = nullptr;
        unsigned index = 0;
        for (auto& child : node->children) {
            if (child) {
                if (index++ == ordinal) {
                    next = child.get();
                    break;
                }
            }
        }
        if (!next || next->parent != node) {
            return nullptr;
        }
        obj = next;
    }
    return obj;
}
inline std::optional<RE::NiTransform> anchorRelative(RE::NiAVObject& root, RE::NiAVObject& shape) {
    RE::NiTransform relative = identityTransform();
    RE::NiAVObject* obj = &shape;
    unsigned depth = 0;
    while (obj != &root) {
        if (!obj || depth++ >= 16 || !validTransform(obj->local)) {
            return {};
        }
        relative = engineCompose(obj->local, relative);
        obj = obj->parent;
    }
    if (!validTransform(relative)) {
        return {};
    }
    return relative;
}
// Use the rendered mesh world transform, not the collision/root pivot.
// Root-chain result is diagnostic and a last resort if mesh world is invalid.
inline std::optional<RE::NiPoint3> meshWorldPoint(RE::NiAVObject& obj, RE::NiPoint3 local) {
    if (!validTransform(obj.world)) {
        return {};
    }
    auto p = enginePoint(obj.world, local);
    if (!finite({p.x, p.y, p.z})) {
        return {};
    }
    return p;
}
inline std::string anchorName(RE::NiAVObject& obj) {
    auto n = obj.name.c_str();
    return n ? std::string(n) : std::string{};
}
// Synchronous game-task fallback only. No file IO or parsing in the late render hook.
// A placed reference reads its model at most once per stable attachment, and the
// entire task permits only one deferred probe across all nearby melee weapons.
inline std::optional<RE::NiPoint3> modelSurface(RE::TESObjectWEAP& weapon, RE::NiAVObject& obj) {
    auto tri = obj.IsTriShape();
    if (!tri || tri->skinInstance || tri->vertexDesc.HasFlag(RE::BSGraphics::Vertex::VF_SKINNED) ||
        !tri->numVertices || !tri->numTriangles) return {};
    std::string path;
    auto current = &weapon;
    for (unsigned i=0; current && i<8; ++i) {
        auto model = current->GetModel();
        if (model && *model) {
            path = anchoring::meshPath(model);
            break;
        }
        if (current->weaponTemplate == current) break;
        current = current->weaponTemplate;
    }
    auto name = anchorName(obj);
    if (path.empty() || name.empty()) return {};
    auto bound = tri->modelBound;
    const anchoring::MeshIdentity live{name,{bound.center.x,bound.center.y,bound.center.z},
        bound.fRadius,tri->numVertices,tri->numTriangles};
    RE::BSResourceNiBinaryStream input(path.c_str());
    if (!input || !input.stream) return {};
    const auto size = input.stream->totalSize;
    if (!size || size > anchoring::maxMeshBytes) return {};
    std::vector<std::uint8_t> data(size);
    if (input.DoRead(data.data(),size) != size) return {};
    auto point = anchoring::nifMeleeAnchor(data,live);
    if (!point) return {};
    return RE::NiPoint3{point->x,point->y,point->z};
}
inline void refineMelee(AnchorState& a, RE::TESObjectWEAP& weapon, RE::NiAVObject& obj,
                        Clock::time_point now) {
    if (!a.retryMelee || now < a.retry || !meleeProbeAvailable) return;
    meleeProbeAvailable = false;
    auto point = triangleAnchor(obj,a.local,true);
    const bool fromCPU = point.has_value();
    if (!point && a.meleeAttempt == 0) point = modelSurface(weapon,obj);
    ++a.meleeAttempt;
    if (point) {
        a.local = *point;
        a.nextMismatch = {};
    }
    a.retryMelee = !point && a.meleeAttempt < anchoring::meleeRetryMS.size();
    if (a.retryMelee) a.retry = now + std::chrono::milliseconds(anchoring::meleeRetryMS[a.meleeAttempt]);
    if (!a.retryMelee && debugLog && meleeProbeLogs++ < 100) {
        REX::INFO("Melee anchor {:08X}: '{}' {} after {} probes, local ({:.2f},{:.2f},{:.2f})",
                  a.formID,anchorName(obj),fromCPU ? "live triangles" : point ? "NIF triangles" : "bounds retained",
                  a.meleeAttempt,a.local.x,a.local.y,a.local.z);
    }
}
inline RE::NiPoint3 weaponAnchor(Key key, RE::NiAVObject& root, RE::TESObjectREFR& item,
                                 RE::NiPointer<RE::NiAVObject>& mesh) {
    auto& a = weaponAnchors[key];
    const auto now = Clock::now();
    const auto id = reinterpret_cast<std::uintptr_t>(&root);
    if (!validTransform(root.world)) {
        a = {};
        return center(root, item);
    }
    if (a.rootID != id || a.formID != item.GetFormID()) {
        a = {};
        a.rootID = id;
        a.formID = item.GetFormID();
    }
    a.last = now;
    auto base = item.GetObjectReference();
    auto weapon = base ? base->As<RE::TESObjectWEAP>() : nullptr;
    const bool melee = weapon && (weapon->IsMeleeWeapon() ||
        (!weapon->IsThrownWeapon() && weapon->HasKeywordString("WeaponTypeUnarmed")));
    if (a.valid) {
        auto obj = resolveAnchor(root, a.path);
        if (obj && reinterpret_cast<std::uintptr_t>(obj) == a.shapeID &&
            (!melee || !obj->GetAppCulled() || !a.retryMelee)) {
            if (melee && a.retryMelee) refineMelee(a,*weapon,*obj,now);
            if (auto p = meshWorldPoint(*obj, a.local)) {
                mesh.reset(obj);
                if (now >= a.nextMismatch) {
                    if (auto local = engineLocalPoint(root.world, *p)) {
                        a.rootLocal = *local;
                        a.fallbackValid = true;
                    }
                    a.nextMismatch = now + std::chrono::seconds(3);
                    if (debugLog) {
                        if (auto relative = anchorRelative(root, *obj)) {
                            auto predicted = enginePoint(root.world, enginePoint(*relative, a.local));
                            float error = distance(*p, predicted);
                            if (std::isfinite(error) && error > 3.f && anchorLogs < 180) {
                                ++anchorLogs;
                                REX::WARN("Anchor hierarchy mismatch {:08X} mesh '{}': {:.2f} units; "
                                          "following mesh world",
                                          item.GetFormID(), anchorName(*obj), error);
                            }
                        }
                    }
                }
                return *p;
            }
            if (a.fallbackValid) {
                return enginePoint(root.world, a.rootLocal);
            }
            return center(root, item);
        }
        a.valid = false;
        a.retry = now;
    }
    if (now >= a.retry) {
        a.retry = now + std::chrono::milliseconds(500);
        struct CandidateShape {
            RE::NiAVObject* obj;
            std::vector<unsigned> path;
            RE::NiPoint3 point;
        };
        std::vector<anchoring::Shape> scores;
        std::vector<CandidateShape> sources;
        std::vector<unsigned> path;
        unsigned budget = 256;

        auto visit = [&](auto&& self, RE::NiAVObject* obj, const std::string& parent,
                         bool excludedParent, unsigned depth) -> void {
            if (!obj || !budget || depth > 12) {
                return;
            }
            --budget;
            const auto name = anchorName(*obj);
            const bool explicitAnchor = anchoring::explicitName(name);
            const bool excludedNode = excludedParent || anchoring::excluded(name);
            if (excludedNode) {
                return;
            }
            if (obj->GetAppCulled() && !explicitAnchor) {
                return;
            }
            if (validTransform(obj->world)) {
                auto geo = obj->IsGeometry();
                if (explicitAnchor || geo) {
                    RE::NiPoint3 point{};
                    float radius = 0.f;
                    if (!explicitAnchor) {
                        point = geo->modelBound.center;
                        radius = geo->modelBound.fRadius * std::abs(obj->world.scale / root.world.scale);
                    }
                    auto p = engineLocalPoint(root.world, enginePoint(obj->world, point));
                    if (p && length({p->x, p->y, p->z}) < 1024.f &&
                        (explicitAnchor || (std::isfinite(radius) && radius > .01f && radius <= 1024.f))) {
                        scores.push_back({{p->x, p->y, p->z}, radius, name, parent, explicitAnchor});
                        sources.push_back({obj, path, point});
                    }
                }
            }
            // Propagate only positive core-part names to their child geometry.
            std::string context = anchoring::semantic(name, melee) > 0.f ? name : parent;
            if (auto node = obj->IsNode()) {
                unsigned ordinal = 0;
                for (auto& child : node->children) {
                    if (child) {
                        path.push_back(ordinal++);
                        self(self, child.get(), context, excludedNode, depth + 1);
                        path.pop_back();
                    }
                }
            }
        };
        visit(visit, &root, "", false, 0);
        if (auto selected = anchoring::choose(scores, melee)) {
            auto chosen = *selected;
            bool triangle = false;
            bool batCenter = anchoring::useBatCenter(scores[chosen], melee);
            if (!scores[chosen].explicitAnchor && !batCenter) {
                auto& first = sources[chosen];
                if (auto point = triangleAnchor(*first.obj, first.point, melee)) {
                    first.point = *point;
                    triangle = true;
                }
                // Try up to two nearby, similarly meaningful body meshes.
                // Avoid selecting a scope or barrel simply because it has CPU data.
                auto meaning = [&](const anchoring::Shape& s) {
                    auto m = anchoring::semantic(s.name, melee);
                    return m == 0.f ? anchoring::semantic(s.parent, melee) * .75f : m;
                };
                if (!triangle) {
                    auto alternatives = scores;
                    alternatives[chosen].radius = 0;
                    for (unsigned attempt = 0; !triangle && attempt < 2; ++attempt) {
                        auto alt = anchoring::choose(alternatives, melee);
                        if (!alt) {
                            break;
                        }
                        alternatives[*alt].radius = 0;
                        if (meaning(scores[*alt]) < std::max(0.f, meaning(scores[chosen]) - .25f) ||
                            length(scores[*alt].center - scores[chosen].center) >
                                scores[chosen].radius * .7f ||
                            scores[*alt].radius < scores[chosen].radius * .3f) {
                            continue;
                        }
                        auto& source = sources[*alt];
                        if (anchoring::useBatCenter(scores[*alt], melee)) {
                            chosen = *alt;
                            batCenter = true;
                            break;
                        }
                        if (auto point = triangleAnchor(*source.obj, source.point, melee)) {
                            source.point = *point;
                            chosen = *alt;
                            triangle = true;
                        }
                    }
                }
            }
            auto& choice = sources[chosen];
            auto& score = scores[chosen];
            // Independent engine-computed bound is an audit of the storage convention.
            // Skinned geometry can use a different bound source; report, don't switch axes heuristically.
            if (auto geo = choice.obj->IsGeometry();
                debugLog && geo && !geo->skinInstance && boundAuditLogs < 64) {
                auto predicted = enginePoint(geo->world, geo->modelBound.center);
                auto legacy = geo->world * geo->modelBound.center;
                float corrected = distance(predicted, geo->worldBound.center),
                      old = distance(legacy, geo->worldBound.center);
                if (std::isfinite(corrected) && std::isfinite(old)) {
                    ++boundAuditLogs;
                    REX::INFO("Anchor matrix audit {:08X}: native bound error {:.3f}, old row math {:.3f}",
                              item.GetFormID(), corrected, old);
                }
            }
            auto p = meshWorldPoint(*choice.obj, choice.point);
            if (!p) {
                return center(root, item);
            }
            mesh.reset(choice.obj);
            a.shapeID = reinterpret_cast<std::uintptr_t>(choice.obj);
            a.path = std::move(choice.path);
            a.local = choice.point;
            if (auto local = engineLocalPoint(root.world, *p)) {
                a.rootLocal = *local;
                a.fallbackValid = true;
            }
            a.valid = true;
            a.meleeAttempt = 0;
            a.retryMelee = melee && !score.explicitAnchor && !batCenter && !triangle;
            if (a.retryMelee) a.retry = now + std::chrono::milliseconds(anchoring::meleeRetryMS.front());
            if (debugLog && anchorLogs++ < 100) {
                REX::INFO("Mesh anchor {:08X}: '{}' parent '{}' local ({:.2f},{:.2f},{:.2f}) radius {:.2f}{}",
                          item.GetFormID(), score.name, score.parent, a.local.x, a.local.y, a.local.z,
                          score.radius,
                          score.explicitAnchor ? " explicit"
                          : batCenter          ? " bat center"
                          : triangle           ? " triangle"
                                               : " bounds fallback");
            }
            return *p;
        }
        if (!a.fallbackValid) {
            if (auto local = engineLocalPoint(root.world, center(root, item))) {
                a.rootLocal = *local;
                a.fallbackValid = true;
            }
        }
    }
    return a.fallbackValid ? enginePoint(root.world, a.rootLocal) : center(root, item);
}
