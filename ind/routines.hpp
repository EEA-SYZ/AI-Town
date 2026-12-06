#pragma once
#include <map_manager.hpp>
#include <param.hpp>
#include <agent.hpp>

namespace twn {

namespace rt {

inline void Observe(Item *item, int &timer, void *param)
{
    auto agent = (Agent *)item;
    agent->Observe(timer, *(PARAM *)param);
}

} // namespace rt

} // namespace twn


