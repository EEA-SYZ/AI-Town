#include <iostream>
#include <string>
#include <dotenv.h>
#include <LLM_conversation.hpp>
#include <map_manager.hpp>
#include <agent.hpp>
#include <render.hpp>
#include <routines.hpp>
#include <filesystem>

int main()
{
    std::filesystem::current_path("C:\\Users\\33260\\Desktop\\AITown");

    dotenv::init();
    std::string url = dotenv::getenv("URL");
    std::string api_key = dotenv::getenv("API_KEY");
    std::string model = dotenv::getenv("MODEL");
    twn::Agent::Init(url, api_key, model);

    twn::rt::PARAM param;
    twn::MapManager map(-2, 2, -2, 2);
    param.map_manager = &map;
    
    auto agent = new twn::Agent("Alice", "暗恋Bob");
    agent->AppendRoutine(twn::rt::Observe);
    map.SetItem(0, 0, agent);
    agent = new twn::Agent("Bob", "对Alice无感");
    agent->AppendRoutine(twn::rt::Observe);
    map.SetItem(0, 2, agent);

    twn::Renderer renderer(map);
    renderer.Draw();

    while (1) {
        map.Tick(&param);
        renderer.Draw();
    }
}

