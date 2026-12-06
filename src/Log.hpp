#ifndef LOG_HPP
#define LOG_HPP

#include <string>

const int LOG_FD = 2;

void logOpen();

void logInfo(const std::string& message);
void logWarn(const std::string& message);
void logError(const std::string& message);

bool logPending();
void logWriteSome();
void logDisable();

#endif
