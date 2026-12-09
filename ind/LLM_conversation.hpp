#pragma once
#include <LLM_API.hpp>
#include <LLM_llama.hpp>

namespace llm {

class LLM : public LLM_API, public LLM_Llama {
public:
    LLM() = default;
    LLM(const std::string& url, const std::string& key, const std::string& model)
        : LLM_API(url, key, model) {}
    LLM(bool llama) : LLM_Llama(), llama_(llama) {}

    bool SingleChat(const std::string& sys_prompt, const std::string& msg, std::string& rpl,
                    USAGE* usg = nullptr, int max_token = -1) override {
        if (llama_) {
            return LLM_Llama::SingleChat(sys_prompt, msg, rpl, usg, max_token);
        } else {
            return LLM_API::SingleChat(sys_prompt, msg, rpl, usg, max_token);
        }
    }
    void SingleChatStream(const std::string& sys_prompt, const std::string& msg,
                         const DELTA_CALLBACK& rpl, const DELTA_CALLBACK& err,
                         USAGE* usg = nullptr, int max_token = -1) override {
        if (llama_) {
            LLM_Llama::SingleChatStream(sys_prompt, msg, rpl, err, usg, max_token);
        } else {
            LLM_API::SingleChatStream(sys_prompt, msg, rpl, err, usg, max_token);
        }
    }
    bool ExtraTurnWithHistory(const nlohmann::json& history, std::string& rpl,
                              USAGE* usg = nullptr, int max_token = -1) override {
        if (llama_) {
            return LLM_Llama::ExtraTurnWithHistory(history, rpl, usg, max_token);
        } else {
            return LLM_API::ExtraTurnWithHistory(history, rpl, usg, max_token);
        }
    }
    void ExtraTurnWithHistoryStream(const nlohmann::json& history,
                                    const DELTA_CALLBACK& rpl, const DELTA_CALLBACK& err,
                                    USAGE* usg = nullptr, int max_token = -1) override {
        if (llama_) {
            LLM_Llama::ExtraTurnWithHistoryStream(history, rpl, err, usg, max_token);
        } else {
            LLM_API::ExtraTurnWithHistoryStream(history, rpl, err, usg, max_token);
        }
    }

    ~LLM() = default;
private:
    bool llama_ = false;
};

} // namespace llm


