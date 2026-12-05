#pragma once
#include <string>
#include <functional>
#include <mutex>
#include <json.hpp>
#include <curl/curl.h>

namespace llm {

class LLM {
public:
    /**
     * @brief 一次请求的 token 用量
     */
    struct USAGE {
        int prompt_tokens = 0;      // 输入 token 数
        int completion_tokens = 0;  // 输出 token 数
        int total_tokens = 0;       // 总 token 数
    };

    /**
     * @brief 流式输出的回调
     *
     * text 为一段增量正文或一条错误描述；
     * 正文回调返回 0 继续接收，返回非 0 立即中止本次对话，错误回调的返回值被忽略。
     */
    using DELTA_CALLBACK = std::function<bool(const std::string& text)>;

    LLM() = default;
    LLM(const std::string& url, const std::string& key, const std::string& model)
        : url_(url), api_key_(key), model_(model) {}

    void SetUrl(const std::string& url) { url_ = url; }
    std::string GetUrl() const { return url_; }
    void SetApiKey(const std::string& key) { api_key_ = key; }
    std::string GetApiKey() const { return api_key_; }
    void SetModel(const std::string& model) { model_ = model; }
    std::string GetModel() const { return model_; }
    /**
     * @brief 单轮对话
     * 
     * @param sys_prompt 系统提示
     * @param msg 用户消息
     * @param rpl 成功时为回复内容，失败时为错误描述
     * @param usg 不为空时写入本次请求的 token 用量
     * @param max_token 输出 token 上限，<= 0 表示使用服务端默认值
     * @return 0 表示成功，非 0 表示失败
     */
    bool SingleChat(const std::string& sys_prompt, const std::string& msg, std::string& rpl,
                    USAGE* usg = nullptr, int max_token = -1);
    /**
     * @brief 单轮对话流式
     * 
     * @param sys_prompt 系统提示
     * @param msg 用户消息
     * @param rpl 正文回调；每收到一段增量回调一次，返回 0 继续接收，返回非 0 立即中止本次对话
     * @param err 错误回调；收到错误描述时回调一次
     * @param usg 不为空时写入本次请求的 token 用量
     * @param max_token 输出 token 上限，<= 0 表示使用服务端默认值
     * @return void
     */
    void SingleChatStream(const std::string& sys_prompt, const std::string& msg,
                          const DELTA_CALLBACK& rpl, const DELTA_CALLBACK& err,
                          USAGE* usg = nullptr, int max_token = -1);
    /**
     * @brief 多轮对话
     * 
     * @param history 历史消息；例：
            nlohmann::json::array({
                {{"role", "system"}, {"content", "你是一个聊天助手"}}, 
                {{"role", "user"}, {"content", "1+1=?"}},
                {{"role", "assistant"}, {"content", "2"}},
                {{"role", "user"}, {"content", "上一轮问题的答案再重复一遍"}},
            })
     * @param rpl 成功时为回复内容，失败时为错误描述
     * @param usg 不为空时写入本次请求的 token 用量
     * @param max_token 输出 token 上限，<= 0 表示使用服务端默认值
     * @return 0 表示成功，非 0 表示失败
     */
    bool ExtraTurnWithHistory(const nlohmann::json& history, std::string& rpl,
                              USAGE* usg = nullptr, int max_token = -1);
    /**
     * @brief 多轮对话流式
     * 
     * @param history 历史消息
     * @param rpl 正文回调；每收到一段增量回调一次，返回 0 继续接收，返回非 0 立即中止本次对话
     * @param err 错误回调；收到错误描述时回调一次
     * @param usg 不为空时写入本次请求的 token 用量
     * @param max_token 输出 token 上限，<= 0 表示使用服务端默认值
     * @return void
     */
    void ExtraTurnWithHistoryStream(const nlohmann::json& history,
                                    const DELTA_CALLBACK& rpl, const DELTA_CALLBACK& err,
                                    USAGE* usg = nullptr, int max_token = -1);

    ~LLM() = default;
private:
    // 返回值约定：0 表示成功，非 0 表示失败
    static constexpr bool kOk = false;
    static constexpr bool kFail = true;

    /**
     * @brief 流式响应接收状态
     */
    struct StreamState {
        const DELTA_CALLBACK* on_reply = nullptr;  // 正文回调
        const DELTA_CALLBACK* on_error = nullptr;  // 错误回调
        USAGE* usage_out = nullptr;               // 用量输出，可为空
        std::string buffer;                       // 尚未解析的 SSE 数据
        std::string raw;                          // 原始响应，非 SSE 时使用
        bool mode_known = false;                  // 是否已判断出响应格式
        bool sse = false;                         // 是否为 SSE 流
        bool done = false;                        // 是否收到 [DONE]
        bool error_reported = false;              // 是否已通过回调上报错误
        bool cancelled = false;                   // 回调是否要求中止
    };

    // 对话
    bool Chat(const nlohmann::json& history, std::string& rpl, USAGE* usg, int max_token);
    void ChatStream(const nlohmann::json& history, const DELTA_CALLBACK& rpl,
                    const DELTA_CALLBACK& err, USAGE* usg, int max_token);
    static nlohmann::json MakeSingleTurnMessages(const std::string& sys_prompt, const std::string& msg);

    // 请求
    static CURLcode PerformRequest(const std::string& endpoint, const std::string& api_key,
                                   const std::string& body, bool stream,
                                   StreamState* state, std::string* body_out, long& http_code);
    static std::string BuildPayload(const std::string& model, const nlohmann::json& messages,
                                    bool stream, int max_token);
    static void EnsureCurlInitialized();
    static size_t OnStreamData(char* ptr, size_t size, size_t nmemb, void* userdata);
    static size_t OnBodyData(char* ptr, size_t size, size_t nmemb, void* userdata);

    // 流式解析
    static bool DetectSseResponse(const std::string& raw, bool& sse);
    static void HandleSseLine(StreamState& state, const std::string& line);
    static void EmitReply(StreamState& state, const std::string& text);
    static void ReportError(StreamState& state, const std::string& text);

    // JSON 处理
    static bool NormalizeMessages(const nlohmann::json& history, nlohmann::json& messages, std::string& err);
    static bool ContentToText(const nlohmann::json& content, std::string& out);
    static bool MessageToText(const nlohmann::json& message, std::string& out);
    static bool ReplyFromJson(const nlohmann::json& response, std::string& out);
    static std::string ErrorFromJson(const nlohmann::json& response);
    static std::string ErrorFromBody(const std::string& body);
    static void FillUsage(const nlohmann::json& usage, USAGE& out);

    // 字符串处理
    static std::string Trim(const std::string& text);
    static std::string TrimLeft(const std::string& text);
    static std::string TruncateText(const std::string& text, size_t max_length);
    static bool StartsWith(const std::string& text, const std::string& prefix);
    static bool IsProperPrefix(const std::string& part, const std::string& whole);

    // 其他
    static std::string BuildEndpoint(const std::string& url);
    static std::string HttpErrorText(long http_code, const std::string& body);

    std::string url_;
    std::string api_key_;
    std::string model_;
};

} // namespace llm

// =============================================================================
// 字符串处理
// =============================================================================

inline std::string llm::LLM::Trim(const std::string& text) {
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && (text[begin] == ' ' || text[begin] == '\t' || text[begin] == '\r' || text[begin] == '\n')) {
        ++begin;
    }
    while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t' || text[end - 1] == '\r' || text[end - 1] == '\n')) {
        --end;
    }
    return text.substr(begin, end - begin);
}

inline std::string llm::LLM::TrimLeft(const std::string& text) {
    size_t begin = 0;
    while (begin < text.size() && (text[begin] == ' ' || text[begin] == '\t' || text[begin] == '\r' || text[begin] == '\n')) {
        ++begin;
    }
    return text.substr(begin);
}

inline std::string llm::LLM::TruncateText(const std::string& text, size_t max_length) {
    if (text.size() <= max_length) {
        return text;
    }
    return text.substr(0, max_length) + "...(已截断)";
}

inline bool llm::LLM::StartsWith(const std::string& text, const std::string& prefix) {
    return text.size() >= prefix.size() && text.compare(0, prefix.size(), prefix) == 0;
}

// 判断 part 是否为 whole 的"未完成前缀"，用于处理被网络分片截断的数据
inline bool llm::LLM::IsProperPrefix(const std::string& part, const std::string& whole) {
    return part.size() < whole.size() && whole.compare(0, part.size(), part) == 0;
}

// =============================================================================
// JSON 处理
// =============================================================================

// content 可能是字符串，也可能是多模态数组（如 [{"type":"text","text":"..."}]）
inline bool llm::LLM::ContentToText(const nlohmann::json& content, std::string& out) {
    if (content.is_string()) {
        out += content.get<std::string>();
        return true;
    }
    if (content.is_array()) {
        bool any = false;
        for (const nlohmann::json& part : content) {
            if (part.is_string()) {
                out += part.get<std::string>();
                any = true;
            } else if (part.is_object()) {
                if (part.contains("text") && part["text"].is_string()) {
                    out += part["text"].get<std::string>();
                    any = true;
                } else if (part.contains("content") && part["content"].is_string()) {
                    out += part["content"].get<std::string>();
                    any = true;
                }
            }
        }
        return any;
    }
    if (content.is_object()) {
        if (content.contains("text") && content["text"].is_string()) {
            out += content["text"].get<std::string>();
            return true;
        }
        if (content.contains("content") && content["content"].is_string()) {
            out += content["content"].get<std::string>();
            return true;
        }
    }
    return false;
}

inline bool llm::LLM::MessageToText(const nlohmann::json& message, std::string& out) {
    if (!message.is_object() || !message.contains("content")) {
        return false;
    }
    return ContentToText(message["content"], out);
}

// 从完整的（非流式）响应中取出回复文本
inline bool llm::LLM::ReplyFromJson(const nlohmann::json& response, std::string& out) {
    if (response.is_object() && response.contains("choices") &&
        response["choices"].is_array() && !response["choices"].empty()) {
        const nlohmann::json& choice = response["choices"][0];
        if (choice.is_object()) {
            if (choice.contains("message") && MessageToText(choice["message"], out)) {
                return true;
            }
            if (choice.contains("delta") && MessageToText(choice["delta"], out)) {
                return true;
            }
            if (choice.contains("text") && choice["text"].is_string()) {
                out += choice["text"].get<std::string>();
                return true;
            }
        }
    }
    // 兼容 Ollama 原生接口、自建代理等返回格式
    if (response.is_object()) {
        if (response.contains("message") && MessageToText(response["message"], out)) {
            return true;
        }
        if (response.contains("response") && response["response"].is_string()) {
            out += response["response"].get<std::string>();
            return true;
        }
        if (response.contains("content") && ContentToText(response["content"], out)) {
            return true;
        }
    }
    return false;
}

// 提取错误描述；response 可以是完整响应，也可以是 error 对象本身
inline std::string llm::LLM::ErrorFromJson(const nlohmann::json& response) {
    const nlohmann::json* error = &response;
    if (response.is_object() && response.contains("error")) {
        error = &response["error"];
    }
    if (error->is_string()) {
        return error->get<std::string>();
    }
    if (error->is_object()) {
        if (error->contains("message") && (*error)["message"].is_string()) {
            return (*error)["message"].get<std::string>();
        }
        if (error->contains("type") && (*error)["type"].is_string()) {
            return (*error)["type"].get<std::string>();
        }
        return error->dump();
    }
    return TruncateText(error->dump(), 512);
}

inline std::string llm::LLM::ErrorFromBody(const std::string& body) {
    const std::string trimmed = Trim(body);
    if (trimmed.empty()) {
        return "服务器未返回任何内容";
    }
    try {
        return ErrorFromJson(nlohmann::json::parse(trimmed));
    } catch (...) {
        return TruncateText(trimmed, 512);
    }
}

// 解析 usage 对象，缺失的字段保持原值
inline void llm::LLM::FillUsage(const nlohmann::json& usage, USAGE& out) {
    if (!usage.is_object()) {
        return;
    }
    if (usage.contains("prompt_tokens") && usage["prompt_tokens"].is_number_integer()) {
        out.prompt_tokens = usage["prompt_tokens"].get<int>();
    }
    if (usage.contains("completion_tokens") && usage["completion_tokens"].is_number_integer()) {
        out.completion_tokens = usage["completion_tokens"].get<int>();
    }
    if (usage.contains("total_tokens") && usage["total_tokens"].is_number_integer()) {
        out.total_tokens = usage["total_tokens"].get<int>();
    }
}

// 校验并规范化历史消息
inline bool llm::LLM::NormalizeMessages(const nlohmann::json& history, nlohmann::json& messages, std::string& err) {
    if (history.is_array()) {
        messages = history;
    } else if (history.is_object() && history.contains("messages") && history["messages"].is_array()) {
        messages = history["messages"];
    } else if (history.is_object() && history.contains("role") && history.contains("content")) {
        messages = nlohmann::json::array();
        messages.push_back(history);
    } else if (history.is_string()) {
        messages = nlohmann::json::array();
        messages.push_back(nlohmann::json{{"role", "user"}, {"content", history.get<std::string>()}});
    } else {
        err = "历史消息格式错误：需要 json 数组，元素形如 {\"role\":\"user\",\"content\":\"...\"}";
        return false;
    }

    if (messages.empty()) {
        err = "历史消息为空";
        return false;
    }

    for (size_t i = 0; i < messages.size(); ++i) {
        const nlohmann::json& message = messages[i];
        if (!message.is_object()) {
            err = "历史消息第 " + std::to_string(i) + " 条不是对象";
            return false;
        }
        if (!message.contains("role") || !message["role"].is_string()) {
            err = "历史消息第 " + std::to_string(i) + " 条缺少字符串类型的 role 字段";
            return false;
        }
        if (!message.contains("content")) {
            err = "历史消息第 " + std::to_string(i) + " 条缺少 content 字段";
            return false;
        }
    }
    return true;
}

// =============================================================================
// 请求构造
// =============================================================================

// 把 URL 补全成 chat/completions 端点：
//   https://api.deepseek.com      -> https://api.deepseek.com/chat/completions
//   https://api.openai.com/v1     -> https://api.openai.com/v1/chat/completions
//   https://x.com/v1/chat/completions -> 原样使用
inline std::string llm::LLM::BuildEndpoint(const std::string& url) {
    std::string endpoint = Trim(url);
    while (!endpoint.empty() && endpoint.back() == '/') {
        endpoint.pop_back();
    }
    if (endpoint.empty()) {
        return endpoint;
    }
    static const std::string kCompletions = "completions";
    if (endpoint.size() >= kCompletions.size() &&
        endpoint.compare(endpoint.size() - kCompletions.size(), kCompletions.size(), kCompletions) == 0) {
        return endpoint;
    }
    if (endpoint.size() >= 5 && endpoint.compare(endpoint.size() - 5, 5, "/chat") == 0) {
        return endpoint + "/completions";
    }
    return endpoint + "/chat/completions";
}

inline std::string llm::LLM::BuildPayload(const std::string& model, const nlohmann::json& messages,
                                          bool stream, int max_token) {
    nlohmann::json payload;
    payload["model"] = model;
    payload["messages"] = messages;
    payload["stream"] = stream;
    if (max_token > 0) {
        payload["max_tokens"] = max_token;
    }
    if (stream) {
        // 请求服务端在流结束时回传本次请求的 token 用量
        payload["stream_options"] = {{"include_usage", true}};
    }
    return payload.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

inline void llm::LLM::EnsureCurlInitialized() {
    static std::once_flag once;
    std::call_once(once, []() { curl_global_init(CURL_GLOBAL_DEFAULT); });
}

inline std::string llm::LLM::HttpErrorText(long http_code, const std::string& body) {
    return "HTTP " + std::to_string(http_code) + ": " + ErrorFromBody(body);
}

// =============================================================================
// HTTP 请求
// =============================================================================

inline CURLcode llm::LLM::PerformRequest(const std::string& endpoint, const std::string& api_key,
                                         const std::string& body, bool stream,
                                         StreamState* state, std::string* body_out, long& http_code) {
    http_code = 0;
    EnsureCurlInitialized();

    CURL* curl = curl_easy_init();
    if (curl == nullptr) {
        return CURLE_FAILED_INIT;
    }

    // 指定 CA 包，不依赖系统证书库
    curl_easy_setopt(curl, CURLOPT_CAINFO, "curl-ca-bundle.crt");

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    headers = curl_slist_append(headers, stream ? "Accept: text/event-stream, application/json"
                                                : "Accept: application/json");
    if (!api_key.empty()) {
        headers = curl_slist_append(headers, ("Authorization: Bearer " + api_key).c_str());
    }
    headers = curl_slist_append(headers, "Expect:");  // 关闭 100-continue

    curl_easy_setopt(curl, CURLOPT_URL, endpoint.c_str());
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "AITown-LLM/1.0");

    if (stream) {
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, OnStreamData);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, state);
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);  // 300 秒无数据视为连接失效
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 300L);
    } else {
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, OnBodyData);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, body_out);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 600L);
    }

    CURLcode result = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return result;
}

inline size_t llm::LLM::OnBodyData(char* ptr, size_t size, size_t nmemb, void* userdata) {
    std::string* body = static_cast<std::string*>(userdata);
    if (body != nullptr) {
        body->append(ptr, size * nmemb);
    }
    return size * nmemb;
}

// =============================================================================
// 流式解析
// =============================================================================

// 把一段正文交给正文回调；回调返回非 0 表示要求中止
inline void llm::LLM::EmitReply(StreamState& state, const std::string& text) {
    if (state.on_reply == nullptr || !(*state.on_reply)) {
        return;
    }
    try {
        if ((*state.on_reply)(text)) {
            state.cancelled = true;
        }
    } catch (...) {
        // 回调内的异常不能穿过 C 代码，直接终止接收
        state.cancelled = true;
    }
}

// 把一条错误描述交给错误回调，同一条错误只上报一次
inline void llm::LLM::ReportError(StreamState& state, const std::string& text) {
    if (state.error_reported || state.cancelled) {
        return;
    }
    state.error_reported = true;
    if (state.on_error == nullptr || !(*state.on_error)) {
        return;
    }
    try {
        (*state.on_error)(text);
    } catch (...) {
        // 回调内的异常不能穿过 C 代码
    }
}

// 判断响应是否为 SSE（data: / event: / id: / 注释行开头）
// 返回 false 表示数据还不够，需要继续等待后续数据
inline bool llm::LLM::DetectSseResponse(const std::string& raw, bool& sse) {
    const std::string head = TrimLeft(raw);
    if (head.empty()) {
        return false;
    }
    static const std::string kMarkers[] = {"data:", "event:", "id:", ":"};
    for (const std::string& marker : kMarkers) {
        if (IsProperPrefix(head, marker)) {
            return false;
        }
    }
    sse = false;
    for (const std::string& marker : kMarkers) {
        if (StartsWith(head, marker)) {
            sse = true;
            break;
        }
    }
    return true;
}

inline void llm::LLM::HandleSseLine(StreamState& state, const std::string& line) {
    const std::string trimmed = Trim(line);
    if (trimmed.empty() || !StartsWith(trimmed, "data:")) {
        return;  // 空行、注释行、id/event 行
    }
    const std::string payload = Trim(trimmed.substr(5));
    if (payload.empty()) {
        return;
    }
    if (payload == "[DONE]") {
        state.done = true;
        return;
    }

    nlohmann::json chunk;
    try {
        chunk = nlohmann::json::parse(payload);
    } catch (...) {
        return;  // 忽略无法解析的增量
    }
    if (!chunk.is_object()) {
        return;
    }

    // 携带用量的数据块，其 choices 通常为空
    if (chunk.contains("usage") && state.usage_out != nullptr) {
        FillUsage(chunk["usage"], *state.usage_out);
    }

    if (chunk.contains("error")) {
        ReportError(state, ErrorFromJson(chunk));
        return;
    }

    std::string text;
    if (ReplyFromJson(chunk, text) && !text.empty()) {
        EmitReply(state, text);
    }
}

inline size_t llm::LLM::OnStreamData(char* ptr, size_t size, size_t nmemb, void* userdata) {
    const size_t total = size * nmemb;
    StreamState* state = static_cast<StreamState*>(userdata);
    if (state == nullptr || total == 0) {
        return total;
    }
    // 已经中止或已上报错误，返回 0 让 libcurl 结束传输
    if (state->cancelled || state->error_reported) {
        return 0;
    }
    try {
        if (!state->mode_known) {
            state->raw.append(ptr, total);
            bool sse = false;
            if (!DetectSseResponse(state->raw, sse)) {
                return total;  // 数据不足，继续等待
            }
            state->mode_known = true;
            state->sse = sse;
            if (sse) {
                state->buffer.swap(state->raw);  // 已判定为 SSE，转入行缓冲
            }
        } else if (state->sse) {
            state->buffer.append(ptr, total);
        } else {
            state->raw.append(ptr, total);
        }

        if (state->sse) {
            size_t pos = std::string::npos;
            while (!state->done && (pos = state->buffer.find('\n')) != std::string::npos) {
                std::string line = state->buffer.substr(0, pos);
                state->buffer.erase(0, pos + 1);
                HandleSseLine(*state, line);
                if (state->cancelled || state->error_reported) {
                    return 0;
                }
            }
        }
    } catch (...) {
        ReportError(*state, "处理流式响应时发生异常");
        return 0;
    }
    return total;
}

// =============================================================================
// 对话
// =============================================================================

inline nlohmann::json llm::LLM::MakeSingleTurnMessages(const std::string& sys_prompt, const std::string& msg) {
    nlohmann::json messages = nlohmann::json::array();
    if (!Trim(sys_prompt).empty()) {
        messages.push_back(nlohmann::json{{"role", "system"}, {"content", sys_prompt}});
    }
    messages.push_back(nlohmann::json{{"role", "user"}, {"content", msg}});
    return messages;
}

inline bool llm::LLM::Chat(const nlohmann::json& history, std::string& rpl, USAGE* usg, int max_token) {
    if (usg != nullptr) {
        *usg = USAGE{};
    }
    if (Trim(url_).empty()) {
        rpl = "未设置请求地址 url";
        return kFail;
    }
    if (Trim(model_).empty()) {
        rpl = "未设置模型名称 model";
        return kFail;
    }

    nlohmann::json messages;
    std::string err;
    if (!NormalizeMessages(history, messages, err)) {
        rpl = err;
        return kFail;
    }

    const std::string body = BuildPayload(model_, messages, false, max_token);
    const std::string endpoint = BuildEndpoint(url_);

    std::string response;
    long http_code = 0;
    CURLcode result = PerformRequest(endpoint, api_key_, body, false, nullptr, &response, http_code);
    if (result != CURLE_OK) {
        rpl = std::string("网络请求失败: ") + curl_easy_strerror(result);
        return kFail;
    }
    if (http_code < 200 || http_code >= 300) {
        rpl = HttpErrorText(http_code, response);
        return kFail;
    }

    nlohmann::json json;
    try {
        json = nlohmann::json::parse(response);
    } catch (const std::exception& e) {
        rpl = std::string("解析响应失败: ") + e.what() + "，原始响应: " + TruncateText(response, 512);
        return kFail;
    }

    if (json.is_object() && json.contains("error")) {
        rpl = ErrorFromJson(json);
        return kFail;
    }

    if (usg != nullptr && json.is_object() && json.contains("usage")) {
        FillUsage(json["usage"], *usg);
    }

    std::string text;
    if (!ReplyFromJson(json, text)) {
        rpl = "响应中没有找到回复内容: " + TruncateText(response, 512);
        return kFail;
    }

    rpl = text;
    return kOk;
}

inline void llm::LLM::ChatStream(const nlohmann::json& history, const DELTA_CALLBACK& rpl,
                                 const DELTA_CALLBACK& err, USAGE* usg, int max_token) {
    auto report_error = [&err](const std::string& text) {
        if (err) {
            err(text);
        }
    };

    if (usg != nullptr) {
        *usg = USAGE{};
    }
    if (Trim(url_).empty()) {
        report_error("未设置请求地址 url");
        return;
    }
    if (Trim(model_).empty()) {
        report_error("未设置模型名称 model");
        return;
    }

    nlohmann::json messages;
    std::string err_text;
    if (!NormalizeMessages(history, messages, err_text)) {
        report_error(err_text);
        return;
    }

    const std::string body = BuildPayload(model_, messages, true, max_token);
    const std::string endpoint = BuildEndpoint(url_);

    StreamState state;
    state.on_reply = &rpl;
    state.on_error = &err;
    state.usage_out = usg;

    long http_code = 0;
    CURLcode result = PerformRequest(endpoint, api_key_, body, true, &state, nullptr, http_code);

    // 回调要求中止，或错误已通过回调上报
    if (state.cancelled || state.error_reported) {
        return;
    }
    if (result != CURLE_OK) {
        report_error(std::string("网络请求失败: ") + curl_easy_strerror(result));
        return;
    }
    if (http_code < 200 || http_code >= 300) {
        report_error(HttpErrorText(http_code, state.raw));
        return;
    }

    if (!state.sse) {
        if (!state.mode_known) {
            if (Trim(state.raw).empty()) {
                report_error("服务器未返回任何数据");
                return;
            }
            state.mode_known = true;  // 数据过短（恰好是前缀），按普通响应处理
        }
        // 服务器忽略了 stream 参数，按普通 JSON 响应处理
        nlohmann::json json;
        try {
            json = nlohmann::json::parse(state.raw);
        } catch (const std::exception& e) {
            report_error(std::string("解析响应失败: ") + e.what() + "，原始响应: " + TruncateText(state.raw, 512));
            return;
        }
        if (json.is_object() && json.contains("error")) {
            report_error(ErrorFromJson(json));
            return;
        }
        if (usg != nullptr && json.is_object() && json.contains("usage")) {
            FillUsage(json["usage"], *usg);
        }
        std::string text;
        if (!ReplyFromJson(json, text)) {
            report_error("响应中没有找到回复内容: " + TruncateText(state.raw, 512));
            return;
        }
        if (!text.empty()) {
            EmitReply(state, text);
        }
        return;
    }

    // 处理最后一行（可能没有以 '\n' 结尾）
    if (!state.done && !state.buffer.empty()) {
        HandleSseLine(state, state.buffer);
    }
}

// =============================================================================
// 对外接口
// =============================================================================

inline bool llm::LLM::SingleChat(const std::string& sys_prompt, const std::string& msg,
                                 std::string& rpl, USAGE* usg, int max_token) {
    if (Trim(msg).empty()) {
        rpl = "用户消息为空";
        if (usg != nullptr) {
            *usg = USAGE{};
        }
        return kFail;
    }
    return Chat(MakeSingleTurnMessages(sys_prompt, msg), rpl, usg, max_token);
}

inline void llm::LLM::SingleChatStream(const std::string& sys_prompt, const std::string& msg,
                                       const DELTA_CALLBACK& rpl, const DELTA_CALLBACK& err,
                                       USAGE* usg, int max_token) {
    if (Trim(msg).empty()) {
        if (usg != nullptr) {
            *usg = USAGE{};
        }
        if (err) {
            err("用户消息为空");
        }
        return;
    }
    ChatStream(MakeSingleTurnMessages(sys_prompt, msg), rpl, err, usg, max_token);
}

inline bool llm::LLM::ExtraTurnWithHistory(const nlohmann::json& history, std::string& rpl,
                                           USAGE* usg, int max_token) {
    return Chat(history, rpl, usg, max_token);
}

inline void llm::LLM::ExtraTurnWithHistoryStream(const nlohmann::json& history,
                                                 const DELTA_CALLBACK& rpl, const DELTA_CALLBACK& err,
                                                 USAGE* usg, int max_token) {
    ChatStream(history, rpl, err, usg, max_token);
}
