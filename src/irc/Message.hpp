#ifndef MESSAGE_HPP
#define MESSAGE_HPP

#include <string>
#include <vector>

struct Message
{
	std::string prefix;
	std::string command;
	std::vector<std::string> params;

	static bool parse(const std::string& line, Message& out);
};

#endif
