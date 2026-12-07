#include <iostream>
#include <string>
#include <dotenv.h>
#include <LLM_conversation.hpp>
#include <map_manager.hpp>
#include <agent.hpp>
#include <render.hpp>
#include <prop.hpp>
#include <routines.hpp>
#include <filesystem>

int main()
{
    // std::filesystem::current_path("C:\\Users\\33260\\Desktop\\AITown");

    dotenv::init();
    std::string url = dotenv::getenv("URL");
    std::string api_key = dotenv::getenv("API_KEY");
    std::string model = dotenv::getenv("MODEL");
    twn::Agent::Init(url, api_key, model);

    twn::rt::PARAM param;
    twn::MapManager map(-5, 5, -5, 5);
    param.map_manager = &map;
    
    auto agent = new twn::Agent("Alice", "暗恋Bob，喜欢追着别人说话");
    agent->AppendRoutine(twn::rt::Observe);
    map.SetItem(0, 0, agent);
    agent = new twn::Agent("Bob", "对Alice无感，喜欢探索世界");
    agent->AppendRoutine(twn::rt::Observe);
    map.SetItem(0, 2, agent);

    for (int i = -5; i <= 5; i++) {
        map.SetItem(i, -5, new twn::Wall());
        map.SetItem(i, 5, new twn::Wall());
    }
    for (int i = -4; i <= 4; i++) {
        map.SetItem(-5, i, new twn::Wall());
        map.SetItem(5, i, new twn::Wall());
    }
    map.SetItem(-2, 0, new twn::House("钟楼", "指针指着12点"));
    map.SetItem(0, -2, new twn::Stone("鹅卵石", "圆润光滑"));
    map.SetItem(2, -3, new twn::Stone("巨石", "粗糙沉重，长满青苔"));

    twn::Renderer renderer(map);
    renderer.Draw();

    while (1) {
        map.Tick(&param);
        renderer.Draw();
    }
}

