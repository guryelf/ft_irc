#include "net/Reactor.hpp"

#include <cerrno>
#include <cstring>
#include <exception>
#include <stdexcept>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include "Limits.hpp"
#include "Log.hpp"
#include "irc/Text.hpp"

namespace
{

const ClientId LISTENER = 0;
const ClientId LOG_OUTPUT = static_cast<ClientId>(-1);

const int DRAIN_POLL_TIMEOUT_MS = 100;

const std::time_t ACCEPT_RETRY_SECONDS = 1;

std::string hostFromAddress(const struct sockaddr_storage& address)
{
	char text[INET6_ADDRSTRLEN];
	const char* result = NULL;

	if (address.ss_family == AF_INET)
	{
		const struct sockaddr_in* ipv4 = reinterpret_cast<const struct sockaddr_in*>(&address);
		result = inet_ntop(AF_INET, &ipv4->sin_addr, text, sizeof(text));
	}
	else if (address.ss_family == AF_INET6)
	{
		const struct sockaddr_in6* ipv6 = reinterpret_cast<const struct sockaddr_in6*>(&address);
		result = inet_ntop(AF_INET6, &ipv6->sin6_addr, text, sizeof(text));
	}
	std::string host = (result != NULL) ? result : "unknown";
	if (host.compare(0, 7, "::ffff:") == 0 && host.find('.') != std::string::npos)
		host.erase(0, 7);
	if (!host.empty() && host[0] == ':')
		host.insert(0, "0");
	return host;
}

int openListeningSocket(int family, const std::string& port, std::string& error)
{
	struct addrinfo hints;
	struct addrinfo* list = NULL;

	std::memset(&hints, 0, sizeof(hints));
	hints.ai_family = family;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;
	if (getaddrinfo(NULL, port.c_str(), &hints, &list) != 0 || list == NULL)
	{
		error = "getaddrinfo failed";
		return -1;
	}

	const int on = 1;
	const int off = 0;
	const char* failedStep = "socket";
	int fd = socket(list->ai_family, list->ai_socktype, list->ai_protocol);
	if (fd >= 0)
	{
		if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)) < 0)
			failedStep = "setsockopt(SO_REUSEADDR)";
		else if (family == AF_INET6 && setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &off, sizeof(off)) < 0)
			failedStep = "setsockopt(IPV6_V6ONLY)";
		else if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0)
			failedStep = "fcntl";
		else if (bind(fd, list->ai_addr, list->ai_addrlen) < 0)
			failedStep = "bind";
		else if (listen(fd, SOMAXCONN) < 0)
			failedStep = "listen";
		else
			failedStep = NULL;
	}
	if (failedStep != NULL)
	{
		error = std::string(failedStep) + ": " + std::strerror(errno);
		if (fd >= 0)
			close(fd);
		fd = -1;
	}
	freeaddrinfo(list);
	return fd;
}

void serviceLog(short revents)
{
	if (revents & (POLLERR | POLLHUP | POLLNVAL))
		logDisable();
	else if (revents & POLLOUT)
		logWriteSome();
}

void logCaught(const char* where, const std::exception& e)
{
	try
	{
		logError(std::string(where) + ": " + e.what());
	}
	catch (const std::exception&)
	{
	}
}

void addPollEntry(std::vector<struct pollfd>& fds, std::vector<ClientId>& ids,
	int fd, short events, ClientId id)
{
	struct pollfd entry;

	entry.fd = fd;
	entry.events = events;
	entry.revents = 0;
	fds.push_back(entry);
	ids.push_back(id);
}

}

Reactor::Connection::Connection(int socketFd, const std::string& peerHost)
	: fd(socketFd),
	  host(peerHost),
	  coreKnows(true),
	  closing(false),
	  closeDeadline(0),
	  dead(false),
	  deadReason("")
{
}

Reactor::Reactor(Core& core, const std::string& port)
	: core_(core), listenFd_(-1), nextId_(1), acceptRetryAt_(0)
{
	std::string ipv6Error;
	listenFd_ = openListeningSocket(AF_INET6, port, ipv6Error);
	if (listenFd_ >= 0)
		return;
	std::string ipv4Error;
	listenFd_ = openListeningSocket(AF_INET, port, ipv4Error);
	if (listenFd_ < 0)
		throw std::runtime_error("cannot listen on port " + port + ": " + ipv4Error);
	logWarn("IPv6 unavailable (" + ipv6Error + "), listening on IPv4 only");
}

Reactor::~Reactor()
{
	for (ConnectionMap::iterator it = connections_.begin(); it != connections_.end(); ++it)
		close(it->second.fd);
	if (listenFd_ >= 0)
		close(listenFd_);
}

void Reactor::run(volatile std::sig_atomic_t& stop)
{
	std::vector<struct pollfd> fds;
	std::vector<ClientId> ids;
	bool draining = false;
	bool stoppedLogged = false;
	std::time_t drainDeadline = 0;

	fds.reserve(limits::MAX_CLIENTS + 2);
	ids.reserve(limits::MAX_CLIENTS + 2);
	for (;;)
	{
		try
		{
			if (stop && !draining)
			{
				draining = true;
				drainDeadline = std::time(NULL) + limits::SHUTDOWN_FLUSH_SECONDS;
				beginShutdown();
			}
			if (draining)
			{
				if (connections_.empty() && !stoppedLogged)
				{
					stoppedLogged = true;
					logInfo("server stopped");
				}
				if ((connections_.empty() && !logPending()) || std::time(NULL) >= drainDeadline)
					return;
			}
			buildPollSet(fds, ids);
		}
		catch (const std::exception& e)
		{
			fds.clear();
			ids.clear();
			logCaught("event loop", e);
		}

		const int ready = poll(fds.empty() ? NULL : &fds[0], fds.size(),
			draining ? DRAIN_POLL_TIMEOUT_MS : limits::POLL_TIMEOUT_MS);
		if (ready < 0)
		{
			if (errno == EINTR)
				continue;
			throw std::runtime_error(std::string("poll: ") + std::strerror(errno));
		}

		const std::time_t now = std::time(NULL);
		try
		{
			for (std::vector<struct pollfd>::size_type i = 0; i < fds.size(); ++i)
			{
				if (fds[i].revents == 0)
					continue;
				if (ids[i] == LISTENER)
					acceptClient(now);
				else if (ids[i] == LOG_OUTPUT)
					serviceLog(fds[i].revents);
				else
					handleEvents(ids[i], fds[i].revents, now);
			}
			if (!draining)
			{
				core_.onTick(now);
				applyEffects(now);
			}
		}
		catch (const std::exception& e)
		{
			logCaught("event loop", e);
		}
		reap(now);
	}
}

void Reactor::buildPollSet(std::vector<struct pollfd>& fds, std::vector<ClientId>& ids) const
{
	fds.clear();
	ids.clear();
	if (listenFd_ >= 0 && std::time(NULL) >= acceptRetryAt_)
		addPollEntry(fds, ids, listenFd_, POLLIN, LISTENER);
	if (logPending())
		addPollEntry(fds, ids, LOG_FD, POLLOUT, LOG_OUTPUT);
	for (ConnectionMap::const_iterator it = connections_.begin(); it != connections_.end(); ++it)
	{
		const Connection& conn = it->second;
		if (conn.dead)
			continue;
		short events = 0;
		if (!conn.closing && core_.wantsInput(it->first))
			events |= POLLIN;
		if (!conn.sendq.empty())
			events |= POLLOUT;
		addPollEntry(fds, ids, conn.fd, events, it->first);
	}
}

void Reactor::acceptClient(std::time_t now)
{
	struct sockaddr_storage address;
	socklen_t length = sizeof(address);
	const int fd = accept(listenFd_, reinterpret_cast<struct sockaddr*>(&address), &length);

	if (fd < 0)
	{
		if (acceptRetryAt_ == 0)
			logWarn("accept() failed (out of file descriptors?): new connections wait");
		acceptRetryAt_ = now + ACCEPT_RETRY_SECONDS;
		return;
	}
	acceptRetryAt_ = 0;
	if (connections_.size() >= limits::MAX_CLIENTS)
	{
		close(fd);
		logWarn("connection refused: server full");
		return;
	}
	if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0)
	{
		close(fd);
		return;
	}
	const ClientId id = nextId_++;
	std::string host;
	try
	{
		host = hostFromAddress(address);
		connections_.insert(std::make_pair(id, Connection(fd, host)));
		core_.onConnect(id, host, now);
	}
	catch (const std::exception& e)
	{
		connections_.erase(id);
		close(fd);
		logCaught("accept", e);
		return;
	}
	applyEffects(now);
	logInfo("client " + toString(id) + " connected from " + host);
}

void Reactor::handleEvents(ClientId id, short revents, std::time_t now)
{
	const ConnectionMap::iterator it = connections_.find(id);

	if (it == connections_.end() || it->second.dead)
		return;
	Connection& conn = it->second;
	try
	{
		if (revents & (POLLERR | POLLNVAL))
		{
			markDead(conn, "Connection error");
			return;
		}
		if (revents & POLLIN)
			readFrom(id, conn, now);
		else if (revents & POLLHUP)
			markDead(conn, "Connection closed");
		if (!conn.dead && (revents & POLLOUT))
			writeTo(conn);
	}
	catch (const std::exception&)
	{
		markDead(conn, "Internal error");
	}
}

void Reactor::readFrom(ClientId id, Connection& conn, std::time_t now)
{
	char buffer[limits::RECV_CHUNK];
	const ssize_t received = recv(conn.fd, buffer, sizeof(buffer), 0);

	if (received <= 0)
	{
		markDead(conn, received == 0 ? "Connection closed" : "Read error");
		return;
	}
	core_.onData(id, std::string(buffer, static_cast<std::size_t>(received)), now);
	applyEffects(now);
}

void Reactor::writeTo(Connection& conn)
{
	const ssize_t sent = send(conn.fd, conn.sendq.data(), conn.sendq.size(), 0);

	if (sent < 0)
	{
		markDead(conn, "Write error");
		return;
	}
	conn.sendq.erase(0, static_cast<std::size_t>(sent));
}

void Reactor::applyEffects(std::time_t now)
{
	core_.takeEffects(effects_);
	for (std::vector<Effect>::size_type i = 0; i < effects_.size(); ++i)
	{
		const Effect& effect = effects_[i];
		const ConnectionMap::iterator it = connections_.find(effect.id);
		if (it == connections_.end())
			continue;
		Connection& conn = it->second;
		if (conn.dead)
			continue;
		try
		{
			if (effect.kind == Effect::SEND)
			{
				if (conn.closing)
					continue;
				if (conn.sendq.size() + effect.data.size() > limits::SENDQ_MAX)
				{
					markDead(conn, "SendQ exceeded");
					continue;
				}
				conn.sendq += effect.data;
			}
			else if (!conn.closing)
			{
				conn.coreKnows = false;
				conn.closing = true;
				conn.closeDeadline = now + limits::CLOSE_FLUSH_SECONDS;
				conn.closeReason = effect.data;
			}
		}
		catch (const std::exception&)
		{
			markDead(conn, "Internal error");
		}
	}
	effects_.clear();
}

void Reactor::markDead(Connection& conn, const char* reason)
{
	if (conn.dead)
		return;
	conn.dead = true;
	conn.deadReason = reason;
}

void Reactor::reap(std::time_t now)
{
	bool closedOne = true;

	while (closedOne)
	{
		closedOne = false;
		ConnectionMap::iterator it = connections_.begin();
		while (it != connections_.end())
		{
			const ConnectionMap::iterator current = it++;
			Connection& conn = current->second;
			if (conn.coreKnows && !conn.dead && !core_.hasClient(current->first))
			{
				conn.coreKnows = false;
				markDead(conn, "Internal error");
			}
			const bool flushed = conn.closing && (conn.sendq.empty() || now >= conn.closeDeadline);
			if (!conn.dead && !flushed)
				continue;
			try
			{
				const ClientId id = current->first;
				const bool tellCore = conn.coreKnows;
				const std::string reason = conn.dead ? conn.deadReason : conn.closeReason;
				if (tellCore)
				{
					core_.onClose(id, reason);
					conn.coreKnows = false;
				}
				close(conn.fd);
				connections_.erase(current);
				acceptRetryAt_ = 0;
				if (tellCore)
				{
					applyEffects(now);
					closedOne = true;
				}
				logInfo("client " + toString(id) + " disconnected: " + reason);
			}
			catch (const std::exception& e)
			{
				logCaught("close", e);
			}
		}
	}
}

void Reactor::beginShutdown()
{
	logInfo("shutting down");
	close(listenFd_);
	listenFd_ = -1;
	core_.onShutdown();
	applyEffects(std::time(NULL));
}
