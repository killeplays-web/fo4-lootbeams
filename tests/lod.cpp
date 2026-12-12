#include "lootbeams/lod.hpp"
#include <cstdlib>
using namespace lootbeams::lod;
void check(bool ok){if(!ok)std::abort();}
int main(){
    using enum Level;
    check(choose(1799,1800,0,far,true)==full);
    check(choose(650,1800,1,full,true)==full);
    check(choose(650,1800,1,medium,true)==medium);
    check(choose(1300,1800,1,medium,true)==far);
    check(choose(1150,1800,1,far,true)==far);
    check(choose(1000,1800,1,far,true)==medium);
    check(choose(1000,1800,2,full,false)==far);
    check(lightRange(1800,2)==600&&lightRange(300,1)==300);
    check(interval(full)==0&&interval(far)>interval(medium));
    for(auto level:{full,medium,far}){
        for(unsigned mask=1;mask<8;++mask){
            unsigned count=0;
            for(unsigned i=0;i<5;++i)count+=visible(level,i,true,mask&1,mask&2,mask&4);
            check(count>=1);
            if(level==far)check(count==1);
        }
    }
}
