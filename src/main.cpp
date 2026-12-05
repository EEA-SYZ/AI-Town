#include "ALL-AI-V3.hpp"
#include <iostream>
#include <dotenv.h>

int main() {
    dotenv::init();
    std::string url = dotenv::getenv("URL"); 
    std::string key = dotenv::getenv("API_KEY");
    if (url.empty()) {
        std::cerr << "环境变量 URL 未设置" << std::endl;
        return -1;
    }
    if (key.empty()) {
        std::cerr << "环境变量 API_KEY 未设置" << std::endl;
        return -1;
    }

    ALL_AI::AI ai(
        std::make_shared<ALL_AI::HttpTransport::CurlHttpTransport>(),
        url,
        key,
        ALL_AI::ALL_AI_ErrorThrow::ALL_AI_NO_ERROR_THROW
    );
    if (!ai.InitAI()) {
        std::cerr << "AI 初始化失败" << std::endl;
        return -1;
    }

    nlohmann::json request_json;
    request_json["model"] = "deepseek-chat";
    request_json["stream"] = false;
    
    nlohmann::json messages = nlohmann::json::array();
    messages.push_back({{"role", "system"}, {"content", "You are a helpful assistant."}});
    std::string msg;
    std::cout << "User: ";
    std::cout.flush();
    std::cin >> msg;
    messages.push_back({{"role", "user"}, {"content", msg}});
    request_json["messages"] = messages;

    try {
        nlohmann::json response = ai.SendRequest_POST(request_json);
        if (response.contains("choices") && !response["choices"].empty()) {
            std::string content = response["choices"][0]["message"]["content"].get<std::string>();
            std::cout << "Assistant: " << content << std::endl;
        } else {
            std::cerr << "响应格式异常: " << response.dump() << std::endl;
        }
    } catch (const std::exception& e) {
        std::cerr << "请求失败: " << e.what() << std::endl;
    }
}


