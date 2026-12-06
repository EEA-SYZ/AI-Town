#include <iostream>
#include <string>
#include <dotenv.h>
#include <LLM_conversation.hpp>

int main()
{
    dotenv::init();
    std::string url = dotenv::getenv("URL");
    std::string api_key = dotenv::getenv("API_KEY");
    std::string model = dotenv::getenv("MODEL");
    llm::LLM llm(url, api_key, model);

    auto history = nlohmann::json::array();
    history.push_back({{"role", "system"}, {"content", "You are a helpful assistant"}});
    while (1) {
        std::cout << "输入你的问题>>> ";
        std::cout.flush();
        std::string msg;
        std::getline(std::cin, msg);
        if (msg == "") break;
        history.push_back({{"role", "user"}, {"content", msg}});
        std::string rpl;
        llm::LLM::USAGE usg;
        llm.ExtraTurnWithHistoryStream(history, [&rpl](const std::string &text){
            std::cout << text;
            rpl += text;
            return 0;
        }, [](const std::string &text){
            std::cerr << "[ERROR: " << text << "]";
            return 0;
        }, &usg);
        std::cout << "[" << usg.total_tokens << " tokens used]" << std::endl;
        history.push_back({{"role", "assistant"}, {"content", rpl}});
    }
}

