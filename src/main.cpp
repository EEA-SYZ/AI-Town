#include <iostream>
#include <string>
#include <dotenv.h>
#include <LLM_conversation.hpp>
#include <map_manager.hpp>
#include <agent.hpp>
#include <render.hpp>
#include <routines.hpp>

int main()
{
    dotenv::init();
    std::string url = dotenv::getenv("URL");
    std::string api_key = dotenv::getenv("API_KEY");
    std::string model = dotenv::getenv("MODEL");
    twn::Agent::Init(url, api_key, model);

    twn::rt::PARAM param;
    twn::MapManager map;
    param.map_manager = &map;
    
    auto agent = new twn::Agent();
    agent->AppendRoutine(twn::rt::Observe);
    map.SetItem(0, 0, agent);

    twn::Renderer renderer(map);
    renderer.Draw();

    while (1) {
        map.Tick(&param);
        renderer.Draw();
    }
}

