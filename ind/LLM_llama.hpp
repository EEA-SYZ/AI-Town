#pragma once
#include <ILLM.hpp>
#include <llama-cpp.h>
#include <ggml-backend.h>

#include <algorithm>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace llm {

/**
 * @brief 基于 llama.cpp 的本地模型实现
 *
 * 模型与推理上下文都是进程级共享的：Init() 只加载一次模型，
 * 之后所有 LLM_Llama 实例共用同一个上下文，请求之间串行执行。
 * 每次对话开始前会清空 KV cache，因此不保留上一轮的上下文。
 *
 * 对话内容按模型自带的 chat template 拼接；模型没有模板时退化为 ChatML。
 *
 * 本地模型会把思维链和正文一起生成（<think>...</think>），这里会把思维链过滤掉，
 * 只把正文交给回调或返回值，与远程接口只返回 content 的行为保持一致。
 */
class LLM_Llama : public ILLM {
public:
    /**
     * @brief 加载本地 GGUF 模型
     *
     * 进程内只需要调用一次；重复调用会卸载旧模型再重新加载。
     *
     * @param model_path GGUF 模型文件路径
     */
    static void Init(std::string model_path);

    LLM_Llama();

    bool SingleChat(const std::string& sys_prompt, const std::string& msg, std::string& rpl,
                    USAGE* usg = nullptr, int max_token = -1) override;
    void SingleChatStream(const std::string& sys_prompt, const std::string& msg,
                         const DELTA_CALLBACK& rpl, const DELTA_CALLBACK& err,
                         USAGE* usg = nullptr, int max_token = -1) override;
    bool ExtraTurnWithHistory(const nlohmann::json& history, std::string& rpl,
                              USAGE* usg = nullptr, int max_token = -1) override;
    void ExtraTurnWithHistoryStream(const nlohmann::json& history,
                                    const DELTA_CALLBACK& rpl, const DELTA_CALLBACK& err,
                                    USAGE* usg = nullptr, int max_token = -1) override;

    ~LLM_Llama();
private:
    // 返回值约定：0 表示成功，非 0 表示失败
    static constexpr bool kOk = false;
    static constexpr bool kFail = true;

    static constexpr uint32_t kMaxContextSize = 8192;  // KV cache 上限（token 数）
    static constexpr int kDefaultMaxToken = 512;       // 未指定输出上限时的默认值
    static constexpr int kMaxThreads = 8;              // 推理线程上限

    static std::mutex mutex_;        // 推理串行化
    static llama_model_ptr model_;   // 共享模型
    static llama_context_ptr ctx_;   // 共享上下文
    static std::string model_path_;  // 已加载的模型路径
    static std::string init_error_;  // 初始化失败原因

    /**
     * @brief 思维链过滤器
     *
     * 模型输出以 <think>...</think>（或  thinking）开头时，把这段内容丢弃，
     * 只保留其后的正文；没有思维链的输出原样透传。
     */
    struct ThinkFilter {
        enum State {
            UNKNOWN,   // 还看不出有没有思维链
            THINKING,  // 正在丢弃思维链
            DONE,      // 已进入正文
        } state = UNKNOWN;
        std::string buffer;  // 尚不能确定归属的文本
        std::string closer;  // 当前思维链的结束标签

        void Feed(const std::string& piece, std::string& visible, bool flush = false);
    };

    /**
     * @brief 执行一次完整推理
     *
     * @param history 历史消息
     * @param on_reply 正文回调；返回非 0 立即中止
     * @param on_error 错误回调
     * @param usg 用量输出，可为空
     * @param max_token 输出 token 上限
     */
    static void Run(const nlohmann::json& history,
                    const DELTA_CALLBACK& on_reply, const DELTA_CALLBACK& on_error,
                    USAGE* usg, int max_token);

    // 输入处理
    static bool NormalizeMessages(const nlohmann::json& history, nlohmann::json& messages, std::string& err);
    static bool ContentToText(const nlohmann::json& content, std::string& out);
    static std::string Trim(const std::string& text);
    static void BuildPrompt(const nlohmann::json& messages, std::string& prompt);
    static bool TokenizePrompt(const std::string& prompt, std::vector<llama_token>& tokens, std::string& err);

    // 推理
    static bool DecodePrompt(llama_batch_ext* batch, const std::vector<llama_token>& tokens, std::string& err);
    static bool DecodeOne(llama_batch_ext* batch, llama_token id, int32_t pos, std::string& err);
    static bool TokenToPiece(llama_token id, std::string& piece, std::string& err);
};

} // namespace llm

inline std::mutex llm::LLM_Llama::mutex_;
inline llama_model_ptr llm::LLM_Llama::model_;
inline llama_context_ptr llm::LLM_Llama::ctx_;
inline std::string llm::LLM_Llama::model_path_;
inline std::string llm::LLM_Llama::init_error_;

// =============================================================================
// 思维链过滤
// =============================================================================

inline void llm::LLM_Llama::ThinkFilter::Feed(const std::string& piece, std::string& visible, bool flush)
{
    static const std::string kOpens[] = {"<think>", " thinking"};

    visible.clear();

    if (state == DONE) {
        if (!flush) {
            visible = piece;
        }
        return;
    }

    buffer += piece;

    if (state == THINKING) {
        const size_t pos = buffer.find(closer);
        if (pos != std::string::npos) {
            visible = buffer.substr(pos + closer.size());
            buffer.clear();
            state = DONE;
            return;
        }
        if (flush) {
            buffer.clear();  // 思维链没闭合，直接丢弃
            return;
        }
        // 保留可能是结束标签前缀的尾巴，其余丢弃
        const size_t keep = closer.size() > 0 ? closer.size() - 1 : 0;
        if (buffer.size() > keep) {
            buffer.erase(0, buffer.size() - keep);
        }
        return;
    }

    // UNKNOWN：跳过前导空白后判断输出是否以思维链标签开头
    size_t begin = 0;
    while (begin < buffer.size()) {
        const char c = buffer[begin];
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
            break;
        }
        ++begin;
    }
    const std::string head = buffer.substr(begin);

    for (const std::string& open : kOpens) {
        if (head.size() >= open.size() && head.compare(0, open.size(), open) == 0) {
            buffer = head.substr(open.size());
            closer = (open == "<think>") ? "</think>" : "";
            state = THINKING;

            const size_t pos = buffer.find(closer);
            if (pos != std::string::npos) {
                visible = buffer.substr(pos + closer.size());
                buffer.clear();
                state = DONE;
            } else {
                const size_t keep = closer.size() > 0 ? closer.size() - 1 : 0;
                if (buffer.size() > keep) {
                    buffer.erase(0, buffer.size() - keep);
                }
            }
            return;
        }
    }

    // 可能只是标签的前半截，等下一段数据再判断
    if (!flush) {
        for (const std::string& open : kOpens) {
            if (open.size() > head.size() && open.compare(0, head.size(), head) == 0) {
                return;
            }
        }
    }

    visible = buffer;
    buffer.clear();
    state = DONE;
}

// =============================================================================
// 初始化
// =============================================================================

inline void llm::LLM_Llama::Init(std::string model_path)
{
    std::lock_guard<std::mutex> lock(mutex_);

    if (model_path.empty()) {
        init_error_ = "模型路径为空";
        return;
    }
    if (model_ != nullptr && ctx_ != nullptr && model_path == model_path_) {
        return;
    }

    // 卸载旧模型
    ctx_.reset();
    model_.reset();
    model_path_.clear();
    init_error_.clear();

    static std::once_flag backend_once;
    std::call_once(backend_once, []() {
        llama_backend_init();
        ggml_backend_load_all();  // 加载 ggml 后端动态库（CPU 等）
    });

    llama_model_params mparams = llama_model_default_params();
    mparams.n_gpu_layers = 0;  // 纯 CPU 推理

    model_.reset(llama_model_load_from_file(model_path.c_str(), mparams));
    if (model_ == nullptr) {
        init_error_ = "加载模型失败: " + model_path;
        return;
    }

    int threads = static_cast<int>(std::thread::hardware_concurrency());
    if (threads <= 0) {
        threads = 4;
    }
    if (threads > kMaxThreads) {
        threads = kMaxThreads;
    }

    const int32_t n_ctx_train = llama_model_n_ctx_train(model_.get());
    uint32_t n_ctx = kMaxContextSize;
    if (n_ctx_train > 0) {
        n_ctx = std::min<uint32_t>(static_cast<uint32_t>(n_ctx_train), kMaxContextSize);
    }

    llama_context_params cparams = llama_context_default_params();
    cparams.n_ctx = n_ctx;
    cparams.n_batch = std::min<uint32_t>(n_ctx, 512);
    cparams.n_ubatch = std::min<uint32_t>(n_ctx, 512);
    cparams.n_outputs_max = 1;  // 每个批次只取最后一个 token 的 logits
    cparams.n_threads = threads;
    cparams.n_threads_batch = threads;

    ctx_.reset(llama_init_from_model(model_.get(), cparams));
    if (ctx_ == nullptr) {
        init_error_ = "创建推理上下文失败";
        model_.reset();
        return;
    }

    model_path_ = std::move(model_path);
}

inline llm::LLM_Llama::LLM_Llama() = default;

inline llm::LLM_Llama::~LLM_Llama() = default;

// =============================================================================
// 输入处理
// =============================================================================

inline std::string llm::LLM_Llama::Trim(const std::string& text)
{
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

// content 可能是字符串，也可能是多模态数组（如 [{"type":"text","text":"..."}]）
inline bool llm::LLM_Llama::ContentToText(const nlohmann::json& content, std::string& out)
{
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

inline bool llm::LLM_Llama::NormalizeMessages(const nlohmann::json& history,
                                              nlohmann::json& messages, std::string& err)
{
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

// 按模型自带的 chat template 拼接对话；没有模板时退化为 ChatML
inline void llm::LLM_Llama::BuildPrompt(const nlohmann::json& messages, std::string& prompt)
{
    std::vector<std::string> roles;
    std::vector<std::string> contents;
    roles.reserve(messages.size());
    contents.reserve(messages.size());

    for (size_t i = 0; i < messages.size(); ++i) {
        const nlohmann::json& message = messages[i];
        std::string content;
        if (!message.contains("content") || !ContentToText(message["content"], content)) {
            content.clear();  // 非文本内容（如工具调用）按空内容处理
        }
        roles.push_back(message["role"].get<std::string>());
        contents.push_back(std::move(content));
    }

    std::vector<llama_chat_message> chat;
    chat.reserve(roles.size());
    for (size_t i = 0; i < roles.size(); ++i) {
        chat.push_back({roles[i].c_str(), contents[i].c_str()});
    }

    const char* tmpl = llama_model_chat_template(model_.get(), nullptr);
    if (tmpl != nullptr) {
        std::vector<char> buffer(4096);
        int32_t n = llama_chat_apply_template(tmpl, chat.data(), chat.size(), true,
                                              buffer.data(), static_cast<int32_t>(buffer.size()));
        if (n > static_cast<int32_t>(buffer.size())) {
            buffer.resize(static_cast<size_t>(n));
            n = llama_chat_apply_template(tmpl, chat.data(), chat.size(), true,
                                          buffer.data(), static_cast<int32_t>(buffer.size()));
        }
        if (n > 0) {
            prompt.assign(buffer.data(), static_cast<size_t>(n));
            return;
        }
    }

    prompt.clear();
    for (size_t i = 0; i < chat.size(); ++i) {
        prompt += "<|im_start|>";
        prompt += chat[i].role;
        prompt += "\n";
        prompt += chat[i].content;
        prompt += "<|im_end|>\n";
    }
    prompt += "<|im_start|>assistant\n";
}

inline bool llm::LLM_Llama::TokenizePrompt(const std::string& prompt,
                                           std::vector<llama_token>& tokens, std::string& err)
{
    const llama_vocab* vocab = llama_model_get_vocab(model_.get());
    if (vocab == nullptr) {
        err = "模型词表不可用";
        return false;
    }

    int32_t n = llama_tokenize(vocab, prompt.data(), static_cast<int32_t>(prompt.size()),
                               nullptr, 0, true, true);
    if (n < 0) {
        n = -n;
    }
    if (n <= 0) {
        err = "分词结果为空";
        return false;
    }

    std::vector<llama_token> buffer(static_cast<size_t>(n));
    int32_t got = llama_tokenize(vocab, prompt.data(), static_cast<int32_t>(prompt.size()),
                                 buffer.data(), static_cast<int32_t>(buffer.size()), true, true);
    if (got < 0) {
        buffer.resize(static_cast<size_t>(-got));
        got = llama_tokenize(vocab, prompt.data(), static_cast<int32_t>(prompt.size()),
                             buffer.data(), static_cast<int32_t>(buffer.size()), true, true);
    }
    if (got <= 0) {
        err = "分词失败";
        return false;
    }

    buffer.resize(static_cast<size_t>(got));
    tokens.swap(buffer);
    return true;
}

// =============================================================================
// 推理
// =============================================================================

inline bool llm::LLM_Llama::DecodePrompt(llama_batch_ext* batch,
                                         const std::vector<llama_token>& tokens, std::string& err)
{
    const int32_t total = static_cast<int32_t>(tokens.size());
    const int32_t n_batch = static_cast<int32_t>(llama_n_batch(ctx_.get()));
    const int32_t chunk = n_batch > 0 ? n_batch : total;

    for (int32_t offset = 0; offset < total; offset += chunk) {
        const int32_t count = std::min(chunk, total - offset);
        llama_batch_ext_clear(batch);
        for (int32_t i = 0; i < count; ++i) {
            const int32_t idx = llama_batch_ext_add_token(batch, 0, tokens[static_cast<size_t>(offset + i)]);
            if (idx < 0) {
                err = "批次添加 token 失败（code " + std::to_string(idx) + "）";
                return false;
            }
            llama_pos pos = offset + i;
            llama_batch_ext_set_pos(batch, idx, &pos);
            if (offset + i == total - 1) {
                llama_batch_ext_set_output_logits(batch, idx, true);
            }
        }
        const int32_t rc = llama_process(ctx_.get(), LLAMA_PROCESS_TYPE_DECODE, batch);
        if (rc != 0) {
            err = "推理失败（code " + std::to_string(rc) + "）";
            return false;
        }
    }
    return true;
}

inline bool llm::LLM_Llama::DecodeOne(llama_batch_ext* batch, llama_token id, int32_t pos, std::string& err)
{
    llama_batch_ext_clear(batch);
    const int32_t idx = llama_batch_ext_add_token(batch, 0, id);
    if (idx < 0) {
        err = "批次添加 token 失败（code " + std::to_string(idx) + "）";
        return false;
    }
    llama_pos p = pos;
    llama_batch_ext_set_pos(batch, idx, &p);
    llama_batch_ext_set_output_logits(batch, idx, true);

    const int32_t rc = llama_process(ctx_.get(), LLAMA_PROCESS_TYPE_DECODE, batch);
    if (rc != 0) {
        err = "推理失败（code " + std::to_string(rc) + "）";
        return false;
    }
    return true;
}

inline bool llm::LLM_Llama::TokenToPiece(llama_token id, std::string& piece, std::string& err)
{
    const llama_vocab* vocab = llama_model_get_vocab(model_.get());
    char buffer[256];
    int32_t n = llama_token_to_piece(vocab, id, buffer, static_cast<int32_t>(sizeof(buffer)), 0, false);
    if (n >= 0) {
        piece.assign(buffer, static_cast<size_t>(n));
        return true;
    }

    std::vector<char> large(static_cast<size_t>(-n));
    n = llama_token_to_piece(vocab, id, large.data(), static_cast<int32_t>(large.size()), 0, false);
    if (n < 0) {
        err = "token 转文本失败";
        return false;
    }
    piece.assign(large.data(), static_cast<size_t>(n));
    return true;
}

inline void llm::LLM_Llama::Run(const nlohmann::json& history,
                                const DELTA_CALLBACK& on_reply, const DELTA_CALLBACK& on_error,
                                USAGE* usg, int max_token)
{
    bool reported = false;
    auto report = [&on_error, &reported](const std::string& text) {
        if (reported) {
            return;
        }
        reported = true;
        if (on_error) {
            try {
                on_error(text);
            } catch (...) {
                // 回调内的异常不外泄
            }
        }
    };

    if (usg != nullptr) {
        *usg = USAGE{};
    }
    if (max_token <= 0) {
        max_token = kDefaultMaxToken;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (model_ == nullptr || ctx_ == nullptr) {
        report(init_error_.empty() ? "本地模型未初始化，请先调用 LLM_Llama::Init" : init_error_);
        return;
    }

    nlohmann::json messages;
    std::string err;
    if (!NormalizeMessages(history, messages, err)) {
        report(err);
        return;
    }

    std::string prompt;
    BuildPrompt(messages, prompt);

    std::vector<llama_token> tokens;
    if (!TokenizePrompt(prompt, tokens, err)) {
        report(err);
        return;
    }

    const uint32_t n_ctx = llama_n_ctx(ctx_.get());
    if (static_cast<uint32_t>(tokens.size()) + static_cast<uint32_t>(max_token) + 1 > n_ctx) {
        report("历史消息过长：prompt 需要 " + std::to_string(tokens.size()) +
               " tokens，上下文上限 " + std::to_string(n_ctx));
        return;
    }

    // 每次对话都从干净的 KV cache 开始
    llama_memory_clear(llama_get_memory(ctx_.get()), true);

    llama_sampler_ptr sampler(llama_sampler_chain_init(llama_sampler_chain_default_params()));
    if (!sampler) {
        report("创建采样器失败");
        return;
    }
    llama_sampler_chain_add(sampler.get(), llama_sampler_init_top_k(40));
    llama_sampler_chain_add(sampler.get(), llama_sampler_init_top_p(0.95f, 1));
    llama_sampler_chain_add(sampler.get(), llama_sampler_init_temp(0.8f));
    llama_sampler_chain_add(sampler.get(), llama_sampler_init_dist(LLAMA_DEFAULT_SEED));

    llama_batch_ext_ptr batch(llama_batch_ext_init(ctx_.get()));
    if (!batch) {
        report("创建推理批次失败");
        return;
    }

    if (!DecodePrompt(batch.get(), tokens, err)) {
        report(err);
        return;
    }

    const llama_vocab* vocab = llama_model_get_vocab(model_.get());
    const int32_t prompt_tokens = static_cast<int32_t>(tokens.size());
    int32_t n_past = prompt_tokens;
    int32_t generated = 0;
    bool aborted = false;
    bool emitted = false;

    ThinkFilter filter;
    std::string visible;

    auto deliver = [&](const std::string& text) -> bool {
        if (text.empty()) {
            return false;
        }
        emitted = true;
        if (!on_reply) {
            return false;
        }
        bool stop = false;
        try {
            stop = on_reply(text);
        } catch (...) {
            stop = true;
        }
        return stop;
    };

    while (generated < max_token) {
        const llama_token id = llama_sampler_sample(sampler.get(), ctx_.get(), -1);
        llama_sampler_accept(sampler.get(), id);
        if (llama_vocab_is_eog(vocab, id)) {
            break;
        }

        std::string piece;
        if (!TokenToPiece(id, piece, err)) {
            report(err);
            break;
        }

        ++generated;
        filter.Feed(piece, visible);
        if (deliver(visible)) {
            aborted = true;
            break;
        }

        if (!DecodeOne(batch.get(), id, n_past, err)) {
            report(err);
            break;
        }
        ++n_past;
    }

    if (!aborted) {
        filter.Feed("", visible, true);
        aborted = deliver(visible);
    }
    if (!aborted && !emitted) {
        report("模型没有输出正文（token 上限可能被思维链占满）");
    }

    if (usg != nullptr) {
        usg->prompt_tokens = prompt_tokens;
        usg->completion_tokens = generated;
        usg->total_tokens = prompt_tokens + generated;
    }
}

// =============================================================================
// 对外接口
// =============================================================================

inline bool llm::LLM_Llama::SingleChat(const std::string& sys_prompt, const std::string& msg,
                                       std::string& rpl, USAGE* usg, int max_token)
{
    if (Trim(msg).empty()) {
        rpl = "用户消息为空";
        if (usg != nullptr) {
            *usg = USAGE{};
        }
        return kFail;
    }

    nlohmann::json history = nlohmann::json::array();
    if (!Trim(sys_prompt).empty()) {
        history.push_back(nlohmann::json{{"role", "system"}, {"content", sys_prompt}});
    }
    history.push_back(nlohmann::json{{"role", "user"}, {"content", msg}});
    return ExtraTurnWithHistory(history, rpl, usg, max_token);
}

inline void llm::LLM_Llama::SingleChatStream(const std::string& sys_prompt, const std::string& msg,
                                             const DELTA_CALLBACK& rpl, const DELTA_CALLBACK& err,
                                             USAGE* usg, int max_token)
{
    if (Trim(msg).empty()) {
        if (usg != nullptr) {
            *usg = USAGE{};
        }
        if (err) {
            err("用户消息为空");
        }
        return;
    }

    nlohmann::json history = nlohmann::json::array();
    if (!Trim(sys_prompt).empty()) {
        history.push_back(nlohmann::json{{"role", "system"}, {"content", sys_prompt}});
    }
    history.push_back(nlohmann::json{{"role", "user"}, {"content", msg}});
    ExtraTurnWithHistoryStream(history, rpl, err, usg, max_token);
}

inline bool llm::LLM_Llama::ExtraTurnWithHistory(const nlohmann::json& history, std::string& rpl,
                                                 USAGE* usg, int max_token)
{
    std::string reply;
    std::string error;
    Run(history,
        [&reply](const std::string& text) {
            reply += text;
            return false;
        },
        [&error](const std::string& text) {
            error = text;
            return false;
        },
        usg, max_token);

    if (!error.empty()) {
        rpl = error;
        return kFail;
    }
    rpl = reply;
    return kOk;
}

inline void llm::LLM_Llama::ExtraTurnWithHistoryStream(const nlohmann::json& history,
                                                       const DELTA_CALLBACK& rpl, const DELTA_CALLBACK& err,
                                                       USAGE* usg, int max_token)
{
    Run(history, rpl, err, usg, max_token);
}
