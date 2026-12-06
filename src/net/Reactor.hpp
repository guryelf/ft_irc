#ifndef REACTOR_HPP
#define REACTOR_HPP

#include <csignal>
#include <ctime>
#include <map>
#include <string>
#include <vector>

#include <poll.h>

#include "irc/Core.hpp"
#include "irc/Effect.hpp"

class Reactor
{
public:
	Reactor(Core& core, const std::string& port);
	~Reactor();

	void run(volatile std::sig_atomic_t& stop);

private:
	struct Connection
	{
		int fd;
		std::string host;
		std::string sendq;
		bool coreKnows;
		bool closing;
		std::time_t closeDeadline;
		std::string closeReason;
		bool dead;
		const char* deadReason;

		Connection(int socketFd, const std::string& peerHost);
	};

	typedef std::map<ClientId, Connection> ConnectionMap;

	Reactor(const Reactor&);
	Reactor& operator=(const Reactor&);

	void buildPollSet(std::vector<struct pollfd>& fds, std::vector<ClientId>& ids) const;
	void acceptClient(std::time_t now);
	void handleEvents(ClientId id, short revents, std::time_t now);
	void readFrom(ClientId id, Connection& conn, std::time_t now);
	void writeTo(Connection& conn);
	void applyEffects(std::time_t now);
	void markDead(Connection& conn, const char* reason);
	void reap(std::time_t now);
	void beginShutdown();

	Core& core_;
	int listenFd_;
	ClientId nextId_;
	std::time_t acceptRetryAt_;
	ConnectionMap connections_;
	std::vector<Effect> effects_;
};

#endif
