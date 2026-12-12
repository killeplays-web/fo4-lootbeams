// Included after anchor_runtime.inc. Registered placed-reference models
// remain in their original engine scene tree. Never reparent them.
inline void bindLate(Placed& b,RE::NiAVObject& weapon,RE::TESObjectREFR& item,RE::NiAVObject* selected,float fade){
    auto beam=b.ref?b.ref->Get3D():nullptr;
    if(!lateHookInstalled||!latePlacedSync||!follow3D||!beam||!beam->parent||!weapon.parent){resetLate(b);return;}
    auto it=weaponAnchors.find(b.key);
    if(it==weaponAnchors.end()||it->second.rootID!=reinterpret_cast<std::uintptr_t>(&weapon)||
       it->second.formID!=item.GetFormID()){resetLate(b);return;}
    auto& a=it->second;
    RE::NiAVObject* mesh=nullptr;RE::NiPoint3 local{};
    if(a.valid){
        if(selected&&reinterpret_cast<std::uintptr_t>(selected)==a.shapeID){mesh=selected;local=a.local;}
    }
    if(!mesh&&a.fallbackValid){mesh=&weapon;local=a.rootLocal;}
    if(!mesh||!finite({local.x,local.y,local.z})){resetLate(b);return;}
    if(b.lateWeapon.get()!=&weapon)b.lateWeapon.reset(&weapon);
    if(b.lateMesh.get()!=mesh)b.lateMesh.reset(mesh);
    if(b.lateBeam.get()!=beam)b.lateBeam.reset(beam);
    b.lateLocal=local;b.lateScale=(solidProbe?1.f:heightPct/75.f)*std::max(.85f,fade);
    b.lateForm=item.GetFormID();
    b.lateHandle=item.GetHandle();
    b.lateUntil=Clock::now()+std::chrono::milliseconds(150);
}
inline bool inTree(const RE::NiAVObject* node,const RE::NiAVObject* root){
    for(unsigned i=0;node&&i<64;++i,node=node->parent)if(node==root)return true;
    return false;
}
using RenderPrepFn=void(*)(RE::Main*,std::uint32_t);
inline std::atomic<RenderPrepFn> originalRenderPrep{nullptr};
inline REL::Trampoline renderTrampoline{"LootBeams late follow"};
inline thread_local bool insideRenderPrep=false;
inline void lateRenderPrep(RE::Main* main,std::uint32_t flags){
    // Exact callsite is under the native renderer lock. Never wait for the
    // task mutex here: a task might itself be waiting for the renderer.
    // We do not perform inventory, reference, settings or material writes.
    auto original=originalRenderPrep.load(std::memory_order_acquire);
    if(!insideRenderPrep&&!insideVisualTask&&lateSession.load(std::memory_order_acquire)){
        std::unique_lock lock(placedMutex,std::try_to_lock);
        if(!lock.owns_lock()){++lateBusy;}
        else if(lateSession.load(std::memory_order_relaxed)&&main==RE::Main::GetSingleton()){
            insideRenderPrep=true;
            ++lateFrames;
            auto world=RE::Main::GetWorldRootNode();
            auto camera=RE::Main::WorldRootCamera();
            auto now=Clock::now();
            if(world&&camera)for(unsigned i=0;i<renderCount;++i){
                auto& b=*renderList[i];
                if(!b.key||!b.lateWeapon||!b.lateMesh||!b.lateBeam)continue;
                auto weapon=b.lateWeapon.get(),mesh=b.lateMesh.get(),beam=b.lateBeam.get();
                // Never resolve handles or release the last scene pointer under the render lock.
                if(now>b.lateUntil||!b.lateForm||b.lateHandle.get_handle()!=b.key||
                    !beam->parent||!inTree(weapon,world)||!inTree(beam,world)||
                    !inTree(mesh,weapon)||!validTransform(mesh->world)){++lateInvalid;continue;}
                auto p=meshWorldPoint(*mesh,b.lateLocal);
                if(!p){++lateInvalid;continue;}
                // No interpolation/deadzone on movement beyond sub-pixel
                // epsilon. Recompute the anchor from the actual mesh pose.
                float drift=distance(*p,beam->world.translate);
                if(std::isfinite(drift)&&drift<.02f)continue;
                auto local=uprightLocal(beam->parent->world,*p,b.lateScale);
                if(!local){++lateInvalid;continue;}
                beam->local=*local;
                RE::NiUpdateData update{};update.camera=camera;
                beam->Update(update);
                b.lastAnchor=*p;b.sampled=true;
                ++lateCorrections;
            }
            if(debugLog){
                static double sum=0,maximum=0;
                static unsigned count=0;
                auto us=std::chrono::duration<double,std::micro>(Clock::now()-now).count();
                sum+=us;maximum=std::max(maximum,us);
                if(++count>=225){
                    renderMeanUS=sum/count;renderMaxUS=maximum;
                    count=0;sum=maximum=0;
                }
            }
            insideRenderPrep=false;
        }
    }
    original(main,flags);
}
inline void installLatePlacedHook(){
    if(lateHookInstalled)return;
    // AE 1.11.240: owner ID 2228913 / RVA C33250. At +1DA, a
    // direct call to ID 2228974 / RVA C38E30 prepares world rendering,
    // after Renderer::Lock and before the subsequent render routine.
    // Verified against user EXE; reject foreign callsite patches.
    REL::Relocation<std::uintptr_t> owner{REL::ID(2228913)},target{REL::ID(2228974)};
    auto base=REX::FModule::GetExecutingModule().GetBaseAddress();
    auto site=owner.address()+0x1DA;
    constexpr unsigned char expected[]{0xE8,0x01,0x5A,0x00,0x00};
    if(owner.address()!=base+0xC33250||target.address()!=base+0xC38E30||
       std::memcmp(reinterpret_cast<const void*>(site),expected,sizeof(expected))!=0){
        REX::WARN("Placed late follow unavailable: exact render callsite mismatch; task fallback");return;
    }
    auto pool=F4SE::GetTrampolineInterface();
    auto memory=pool?pool->AllocateFromBranchPool(64):nullptr;
    if(!memory){REX::WARN("Placed late follow unavailable: no branch pool; task fallback");return;}
    auto displacement=static_cast<std::int64_t>(reinterpret_cast<std::uintptr_t>(memory))-static_cast<std::int64_t>(site+5);
    if(displacement<std::numeric_limits<std::int32_t>::min()||displacement>std::numeric_limits<std::int32_t>::max()-64){
        REX::WARN("Placed late follow unavailable: branch pool out of range; task fallback");return;
    }
    renderTrampoline.set_trampoline(memory,64);
    originalRenderPrep.store(reinterpret_cast<RenderPrepFn>(target.address()),std::memory_order_release);
    renderTrampoline.write_call<5>(site,lateRenderPrep);
    lateHookInstalled=true;
    REX::INFO("Placed late follow installed: AE render preparation call C3342A");
}
