#pragma once
#include <map_manager.hpp>
#include <param.hpp>
#include <agent.hpp>
#include <prop.hpp>

namespace twn {

namespace rt {

inline void Observe(Item *item, int &timer, void *param)
{
    ((Agent *)item)->Observe(timer, *(PARAM *)param);
}

inline void Interacted(Item *item, int &timer, void *param)
{
    ((Prop *)item)->InteractedRoutine(timer, *(PARAM *)param);
}

} // namespace rt

} // namespace twn


