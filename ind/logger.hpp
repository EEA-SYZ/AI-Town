#pragma once
#include <string>
#include <fstream>
#include <ctime>

namespace logger {

inline std::string GetDate()
{
    auto t = std::time(nullptr);
    char buf[80];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", std::localtime(&t));
    return buf;
}
inline std::string GetTime()
{
    auto t = std::time(nullptr);
    char buf[80];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&t));
    return buf;
}

inline const std::string file_index = GetDate() + "-" + std::to_string(std::time(nullptr));

inline void Log()
{
    std::ofstream log_file("./log/log-" + file_index + ".log", std::ios::app);
    if (!log_file.is_open()) {
        std::cerr << "failed to open log file" << std::endl;
        exit(-1);
    }
    log_file << std::endl;
    log_file.close();
}
inline void Log(const std::string &header, const std::string &msg, 
    const std::string &file, int line)
{
    std::ofstream log_file("./log/log-" + file_index + ".log", std::ios::app);
    if (!log_file.is_open()) {
        std::cerr << "failed to open log file" << std::endl;
        exit(-1);
    }
    log_file << header << ": " << msg << " [" << file << ":" << line << "] [" << GetTime() << "]" << std::endl;
    log_file.close();
}
inline void Err(const std::string &header, const std::string &msg, 
    const std::string &file, int line)
{
    std::ofstream log_file("./log/err-" + file_index + ".log", std::ios::app);
    if (!log_file.is_open()) {
        std::cerr << "failed to open err file" << std::endl;
        exit(-1);
    }
    log_file << header << ": " << msg << " [" << file << ":" << line << "] [" << GetTime() << "]" << std::endl;
    log_file.close();
}

} // namespace log

