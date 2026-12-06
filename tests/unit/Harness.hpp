#ifndef HARNESS_HPP
#define HARNESS_HPP

#include <ctime>
#include <string>
#include <vector>

#include "irc/Core.hpp"

struct Harness
{
	Core core;
	std::time_t now;
	std::vector<Effect> effects;

	Harness() : core("secret", 1000), now(1000)
	{
	}

	void connect(ClientId id)
	{
		core.onConnect(id, "127.0.0.1", now);
	}

	void registerClient(ClientId id, const std::string& nick)
	{
		connect(id);
		send(id, "PASS secret\r\nNICK " + nick + "\r\nUSER " + nick + " 0 * :Real Name\r\n");
		flush();
	}

	void send(ClientId id, const std::string& bytes)
	{
		core.onData(id, bytes, now);
	}

	void tick(std::time_t seconds)
	{
		now += seconds;
		core.onTick(now);
	}

	void flush()
	{
		core.takeEffects(effects);
	}

	std::vector<std::string> sentTo(ClientId id) const
	{
		std::vector<std::string> lines;
		for (std::vector<Effect>::size_type i = 0; i < effects.size(); ++i)
		{
			const Effect& effect = effects[i];
			if (effect.kind == Effect::SEND && effect.id == id)
				lines.push_back(effect.data.substr(0, effect.data.size() - 2));
		}
		return lines;
	}

	std::string joinedTo(ClientId id) const
	{
		const std::vector<std::string> lines = sentTo(id);
		std::string joined;
		for (std::vector<std::string>::size_type i = 0; i < lines.size(); ++i)
		{
			if (i > 0)
				joined += '\n';
			joined += lines[i];
		}
		return joined;
	}

	std::string codesTo(ClientId id) const
	{
		const std::vector<std::string> lines = sentTo(id);
		std::string codes;
		for (std::vector<std::string>::size_type i = 0; i < lines.size(); ++i)
		{
			const std::string::size_type start = lines[i].find(' ') + 1;
			if (i > 0)
				codes += ' ';
			codes += lines[i].substr(start, lines[i].find(' ', start) - start);
		}
		return codes;
	}

	bool closed(ClientId id) const
	{
		for (std::vector<Effect>::size_type i = 0; i < effects.size(); ++i)
		{
			if (effects[i].kind == Effect::CLOSE && effects[i].id == id)
				return true;
		}
		return false;
	}
};

#endif
