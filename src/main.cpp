#include <iostream>
#include <string>
#include <dotenv.h>
#include <LLM_conversation.hpp>
#include <map_manager.hpp>
#include <agent.hpp>
#include <render.hpp>
#include <logger.hpp>
#include <prop.hpp>
#include <routines.hpp>
#include <filesystem>

int main()
{
    // std::filesystem::current_path("C:\\Users\\33260\\Desktop\\AITown");

    dotenv::init();
    auto use_api = dotenv::getenv("USE_API");
    if (use_api == "1") {
        logger::Log("llm", "using api", __FILE__, __LINE__);
        auto url = dotenv::getenv("URL");
        auto api_key = dotenv::getenv("API_KEY");
        auto model = dotenv::getenv("MODEL");
        twn::Agent::Init(url, api_key, model);
    } else {
        logger::Log("llm", "using llama", __FILE__, __LINE__);
        auto model_path = dotenv::getenv("MODEL_PATH");
        llm::LLM_Llama::Init(model_path);
        twn::Agent::Init();
    }

    twn::rt::PARAM param;
    twn::MapManager map(-5, 5, -5, 5);
    param.map_manager = &map;
    
    twn::Item *item = new twn::Agent("Alice", "喜欢Bob，喜欢追着别人说话");
    item->AppendRoutine(twn::rt::Observe);
    map.SetItem(0, 0, item);
    item = new twn::Agent("Bob", "喜欢探索世界，喜欢拍照摄影");
    item->AppendRoutine(twn::rt::Observe);
    map.SetItem(0, 2, item);

    for (int i = -5; i <= 5; i++) {
        item = new twn::Wall();
        item->AppendRoutine(twn::rt::Interacted);
        map.SetItem(i, -5, item);

        item = new twn::Wall();
        item->AppendRoutine(twn::rt::Interacted);
        map.SetItem(i, 5, item);
    }
    for (int i = -4; i <= 4; i++) {
        item = new twn::Wall();
        item->AppendRoutine(twn::rt::Interacted);
        map.SetItem(-5, i, item);

        item = new twn::Wall();
        item->AppendRoutine(twn::rt::Interacted);
        map.SetItem(5, i, item);
    }
    item = new twn::House("钟楼", "指针指着12点");
    item->AppendRoutine(twn::rt::Interacted);
    map.SetItem(-2, 0, item);

    item = new twn::Stone("鹅卵石", "圆润光滑");
    item->AppendRoutine(twn::rt::Interacted);
    map.SetItem(0, -2, item);
    
    item = new twn::Stone("巨石", "粗糙沉重，长满青苔");
    item->AppendRoutine(twn::rt::Interacted);
    map.SetItem(2, -3, item);

    twn::Renderer renderer(map);
    renderer.Draw();

    while (1) {
        map.Tick(&param);
        renderer.Draw();
    }
}

