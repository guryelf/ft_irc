#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <ctime>
#include <set>
#include <string>

#include "irc/Effect.hpp"

struct Client
{
	Client(ClientId clientId, const std::string& clientHost, std::time_t now);

	std::string mask() const;
	std::string displayNick() const;

	ClientId id;
	std::string host;

	std::string nick;
	std::string user;
	std::string realname;

	bool passOk;
	bool capNegotiating;
	bool registered;
	bool invisible;

	std::string inbuf;
	bool discarding;
	bool throttled;
	unsigned floodTokens;
	std::time_t floodRefilledAt;

	std::time_t connectedAt;
	std::time_t lastActivity;
	bool pingPending;
	std::time_t pingSentAt;

	std::set<std::string> channels;
};

#endif
