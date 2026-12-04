// Included inside lootbeams::visual after center(). No renderer-buffer reads.
struct AnchorState {
    std::uintptr_t rootID=0,shapeID=0;
    RE::TESFormID formID=0;
    std::vector<unsigned> path;
    RE::NiPoint3 local{},rootLocal{};
    bool valid=false,fallbackValid=false;
    Clock::time_point last{},retry{};
};
inline std::unordered_map<Key,AnchorState> weaponAnchors;
inline unsigned anchorLogs=0;
inline bool validTransform(const RE::NiTransform& t){
    if(!finite({t.translate.x,t.translate.y,t.translate.z})||!std::isfinite(t.scale)||std::abs(t.scale)<.001f||std::abs(t.scale)>1000.f)return false;
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)if(!std::isfinite(t.rotate.entry[i][j]))return false;
    return true;
}
inline RE::NiAVObject* resolveAnchor(RE::NiAVObject& root,const std::vector<unsigned>& path){
    auto obj=&root;
    for(auto ordinal:path){
        auto node=obj->IsNode();if(!node)return nullptr;
        RE::NiAVObject* next=nullptr;unsigned index=0;
        for(auto& child:node->children)if(child){if(index++==ordinal){next=child.get();break;}}
        if(!next||next->parent!=node)return nullptr;
        obj=next;
    }
    return obj;
}
inline std::string anchorName(RE::NiAVObject& obj){
    auto n=obj.name.c_str();return n?std::string(n):std::string{};
}
inline RE::NiPoint3 weaponAnchor(Key key,RE::NiAVObject& root,RE::TESObjectREFR& item,float /*dt*/){
    auto& a=weaponAnchors[key];const auto now=Clock::now();
    const auto id=reinterpret_cast<std::uintptr_t>(&root);
    if(!validTransform(root.world))return center(root,item);
    if(a.rootID!=id||a.formID!=item.GetFormID()){
        a={};a.rootID=id;a.formID=item.GetFormID();
    }
    a.last=now;
    if(a.valid){
        auto obj=resolveAnchor(root,a.path);
        if(obj&&reinterpret_cast<std::uintptr_t>(obj)==a.shapeID){
            // Shape-local point, current transform; no lagging world filter.
            if(validTransform(obj->world)){
                auto p=obj->world*a.local;
                if(finite({p.x,p.y,p.z}))return p;
            }
            if(a.fallbackValid)return root.world*a.rootLocal;
            return center(root,item);
        }
        a.valid=false;a.retry=now;
    }
    if(now>=a.retry){
        a.retry=now+std::chrono::milliseconds(500);
        struct CandidateShape{RE::NiAVObject* obj;std::vector<unsigned> path;RE::NiPoint3 point;};
        std::vector<anchoring::Shape> scores;std::vector<CandidateShape> sources;
        std::vector<unsigned> path;unsigned budget=256;
        const auto inv=root.world.Invert();
        auto visit=[&](auto&& self,RE::NiAVObject* obj,const std::string& parent,unsigned depth)->void{
            if(!obj||!budget||depth>12)return;
            --budget;
            const auto name=anchorName(*obj);
            const bool explicitAnchor=anchoring::explicitName(name);
            if(obj->GetAppCulled()&&!explicitAnchor)return;
            if(validTransform(obj->world)){
                auto geo=obj->IsGeometry();
                if(explicitAnchor||geo){
                    RE::NiPoint3 point{};float radius=0.f;
                    if(!explicitAnchor){point=geo->modelBound.center;radius=geo->modelBound.fRadius*std::abs(obj->world.scale/root.world.scale);}
                    auto p=inv*(obj->world*point);
                    if(finite({p.x,p.y,p.z})&&length({p.x,p.y,p.z})<1024.f&&
                        (explicitAnchor||(std::isfinite(radius)&&radius>.01f&&radius<=1024.f))){
                        scores.push_back({{p.x,p.y,p.z},radius,name,parent,explicitAnchor});
                        sources.push_back({obj,path,point});
                    }
                }
            }
            // Don't propagate the name of the entire gun to all accessories.
            std::string context=depth>0&&anchoring::semantic(name)!=0.f?name:parent;
            if(auto node=obj->IsNode()){
                unsigned ordinal=0;
                for(auto& child:node->children)if(child){
                    path.push_back(ordinal++);self(self,child.get(),context,depth+1);path.pop_back();
                }
            }
        };
        visit(visit,&root,"",0);
        if(auto selected=anchoring::choose(scores)){
            auto& choice=sources[*selected];auto& score=scores[*selected];
            a.shapeID=reinterpret_cast<std::uintptr_t>(choice.obj);a.path=std::move(choice.path);a.local=choice.point;
            a.rootLocal={score.center.x,score.center.y,score.center.z};a.fallbackValid=true;a.valid=true;
            if(debugLog&&anchorLogs++<80)REX::INFO("Mesh anchor {:08X}: '{}' parent '{}' local ({:.2f},{:.2f},{:.2f}) radius {:.2f}{}",item.GetFormID(),score.name,score.parent,a.local.x,a.local.y,a.local.z,score.radius,score.explicitAnchor?" explicit":"");
            return choice.obj->world*a.local;
        }
        if(!a.fallbackValid){
            a.rootLocal=inv*center(root,item);
            a.fallbackValid=finite({a.rootLocal.x,a.rootLocal.y,a.rootLocal.z});
        }
    }
    return a.fallbackValid?root.world*a.rootLocal:center(root,item);
}
