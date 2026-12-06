#ifndef TEXT_HPP
#define TEXT_HPP

#include <string>
#include <vector>

std::string ircLower(const std::string& text);

bool isValidNick(const std::string& nick);

bool isValidChannelName(const std::string& name);

bool looksLikeChannel(const std::string& target);

std::vector<std::string> splitComma(const std::string& list);

std::string toString(unsigned long value);

std::string asciiUpper(const std::string& text);

std::string asParam(const std::string& text);

#endif
