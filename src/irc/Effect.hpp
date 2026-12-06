#ifndef EFFECT_HPP
#define EFFECT_HPP

#include <string>

typedef unsigned long ClientId;

struct Effect
{
	enum Kind
	{
		SEND,
		CLOSE
	};

	Kind kind;
	ClientId id;
	std::string data;

	Effect(Kind effectKind, ClientId target, const std::string& payload)
		: kind(effectKind), id(target), data(payload)
	{
	}
};

#endif
