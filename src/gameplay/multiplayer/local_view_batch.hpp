#pragma once

#include <array>
#include <functional>
#include <stdexcept>

namespace halo2 {

// Keep each camera's local storage alive until the last native query has
// retired. The continuations only borrow their immediate caller's stack.
// No callable or reference can leave this invocation. Even on an exception
// the suspended scopes unwind in reverse order on this same executor.
template<class Collect>
void prepare_local_views(unsigned count,bool defer,const Collect& collect) {
    constexpr unsigned capacity=4;
    if((defer && !count) || count>capacity)throw std::logic_error("Invalid local camera count");
    std::array<std::function<void()>,capacity> ready;
    const auto visit=[&](auto& next,unsigned view)->void {
        bool published=false;
        collect(view,[&](const auto& submit) {
            if(published)throw std::logic_error("Repeated local camera packet");
            published=true;
            if(!defer){submit();return;}
            ready[view]=std::cref(submit);
            if(view+1<count)next(next,view+1);
            else for(unsigned i=0;i<count;++i)ready[i]();
            ready[view]={};
        });
        // The inline Theater path can deliberately omit other subjects.
        if(defer && !published)throw std::logic_error("Missing local camera packet");
    };
    if(defer)visit(visit,0);
    else for(unsigned i=0;i<count;++i)visit(visit,i);
}

} // namespace halo2
