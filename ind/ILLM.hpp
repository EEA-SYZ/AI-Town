#pragma once
#include <json.hpp>

namespace llm {

class ILLM{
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

    ILLM() = default;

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
    virtual bool SingleChat(const std::string& sys_prompt, const std::string& msg, std::string& rpl,
                            USAGE* usg = nullptr, int max_token = -1) = 0;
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
    virtual void SingleChatStream(const std::string& sys_prompt, const std::string& msg,
                                 const DELTA_CALLBACK& rpl, const DELTA_CALLBACK& err,
                                 USAGE* usg = nullptr, int max_token = -1) = 0;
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
    virtual bool ExtraTurnWithHistory(const nlohmann::json& history, std::string& rpl,
                                      USAGE* usg = nullptr, int max_token = -1) = 0;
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
    virtual void ExtraTurnWithHistoryStream(const nlohmann::json& history,
                                            const DELTA_CALLBACK& rpl, const DELTA_CALLBACK& err,
                                            USAGE* usg = nullptr, int max_token = -1) = 0;

    ~ILLM() = default;
};

} // namespace llm

