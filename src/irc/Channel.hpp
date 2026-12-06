#ifndef CHANNEL_HPP
#define CHANNEL_HPP

#include <cstddef>
#include <ctime>
#include <set>
#include <string>

#include "irc/Effect.hpp"

class Channel
{
public:
	explicit Channel(const std::string& channelName);

	std::string name;
	std::string topic;
	std::string topicSetter;
	std::time_t topicSetAt;
	std::string key;
	std::size_t limit;
	bool inviteOnly;
	bool topicRestricted;

	void addMember(ClientId id, bool asOperator);
	void removeMember(ClientId id);
	void setOperator(ClientId id, bool op);
	void invite(ClientId id);
	void uninvite(ClientId id);

	bool isMember(ClientId id) const;
	bool isOperator(ClientId id) const;
	bool isInvited(ClientId id) const;
	bool empty() const;
	std::size_t size() const;
	const std::set<ClientId>& members() const;

	std::string modes(bool withParams) const;

private:
	std::set<ClientId> members_;
	std::set<ClientId> operators_;
	std::set<ClientId> invited_;
};

#endif
