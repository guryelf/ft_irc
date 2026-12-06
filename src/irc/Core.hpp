#ifndef CORE_HPP
#define CORE_HPP

#include <cstddef>
#include <ctime>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "irc/Channel.hpp"
#include "irc/Client.hpp"
#include "irc/Effect.hpp"
#include "irc/IrcError.hpp"
#include "irc/Message.hpp"
#include "irc/Numerics.hpp"

class Core
{
public:
	Core(const std::string& password, std::time_t startedAt);

	void onConnect(ClientId id, const std::string& host, std::time_t now);
	void onData(ClientId id, const std::string& bytes, std::time_t now);
	void onClose(ClientId id, const std::string& reason);
	void onTick(std::time_t now);
	void onShutdown();

	bool wantsInput(ClientId id) const;
	bool hasClient(ClientId id) const;
	void takeEffects(std::vector<Effect>& out);

private:
	struct CommandSpec
	{
		typedef void (Core::*Handler)(Client&, const Message&);

		Handler handler;
		std::size_t minParams;
		bool needsRegistration;

		CommandSpec();
		CommandSpec(Handler commandHandler, std::size_t requiredParams, bool registeredOnly);
	};

	typedef std::map<ClientId, Client> ClientMap;
	typedef std::map<std::string, ClientId> NickMap;
	typedef std::map<std::string, Channel> ChannelMap;
	typedef std::map<std::string, CommandSpec> CommandMap;

	Core(const Core&);
	Core& operator=(const Core&);

	void processInput(ClientId id, std::time_t now);
	void refillFlood(Client& client, std::time_t now);
	void dispatch(Client& client, const Message& msg);
	void checkLiveness(std::time_t now);

	Client* findClient(ClientId id);
	void setNick(Client& client, const std::string& nick);
	std::set<ClientId> peersOf(const Client& client) const;
	void removeClient(ClientId id, const std::string& quitReason);
	void disconnect(ClientId id, const std::string& reason);

	Client* findClientByNick(const std::string& nick);
	Channel* findChannel(const std::string& name);
	Channel& requireChannel(const std::string& name);
	void requireMember(const Channel& channel, const Client& client) const;
	void requireOperator(const Channel& channel, const Client& client) const;
	void leaveChannel(Client& client, const std::string& channelKey);

	void sendLine(ClientId id, const std::string& line);
	void sendToAll(const std::set<ClientId>& ids, const std::string& line);
	void broadcast(const Channel& channel, const std::string& line);
	void broadcastExcept(const Channel& channel, const std::string& line, ClientId except);
	void reply(const Client& client, Numeric code, const std::string& params);
	void reply(const Client& client, Numeric code, const std::string& params, const std::string& text);
	void replyError(const Client& client, const IrcError& error);
	void sendTopic(const Client& client, const Channel& channel);
	void sendNames(const Client& client, const Channel& channel);

	void cmdCap(Client& client, const Message& msg);
	void cmdPass(Client& client, const Message& msg);
	void cmdNick(Client& client, const Message& msg);
	void cmdUser(Client& client, const Message& msg);
	void cmdPing(Client& client, const Message& msg);
	void cmdPong(Client& client, const Message& msg);
	void cmdQuit(Client& client, const Message& msg);
	void tryCompleteRegistration(Client& client);
	void sendWelcome(const Client& client);

	void cmdJoin(Client& client, const Message& msg);
	void cmdPart(Client& client, const Message& msg);
	void cmdTopic(Client& client, const Message& msg);
	void cmdNames(Client& client, const Message& msg);
	void cmdWho(Client& client, const Message& msg);
	void joinChannel(Client& client, const std::string& name, const std::string& key);
	void sendWhoReply(const Client& client, const std::string& channelName, const Client& member, bool isOperator);

	void cmdPrivmsg(Client& client, const Message& msg);
	void cmdNotice(Client& client, const Message& msg);
	void relayMessage(Client& client, const Message& msg, bool isNotice);
	void deliverMessage(const Client& sender, const std::string& command,
		const std::string& target, const std::string& text);

	void cmdKick(Client& client, const Message& msg);
	void cmdInvite(Client& client, const Message& msg);
	void cmdMode(Client& client, const Message& msg);
	void channelMode(Client& client, const Message& msg);
	void userMode(Client& client, const Message& msg);

	std::string password_;
	std::string createdAt_;
	std::time_t now_;
	ClientMap clients_;
	NickMap nicks_;
	ChannelMap channels_;
	CommandMap commands_;
	std::vector<Effect> outbox_;
};

#endif
