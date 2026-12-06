#pragma once
#include <string>
#include <fstream>
#include <ctime>

namespace logger {

inline std::string GetTime()
{
    char time[80];
    strftime(time, sizeof(time), "%Y-%m-%d %H:%M:%S", localtime(nullptr));
    return std::string(time);
}
inline void Log(const std::string &header, const std::string &msg, 
    const std::string &file, int line)
{
    std::ofstream log_file("./log/log.txt", std::ios::app);
    log_file << header << ": " << msg << " [" << file << ":" << line << "] [" << GetTime() << "]" << std::endl;
    log_file.close();
}
inline void Err(const std::string &header, const std::string &msg, 
    const std::string &file, int line)
{
    std::ofstream log_file("./log/err.txt", std::ios::app);
    log_file << header << ": " << msg << " [" << file << ":" << line << "] [" << GetTime() << "]" << std::endl;
    log_file.close();
}

} // namespace log

