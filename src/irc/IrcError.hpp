#ifndef IRCERROR_HPP
#define IRCERROR_HPP

#include <exception>
#include <string>

#include "irc/Numerics.hpp"

class IrcError : public std::exception
{
public:
	IrcError(Numeric code, const std::string& params, const std::string& text);
	virtual ~IrcError() throw();

	virtual const char* what() const throw();
	Numeric code() const;
	const std::string& params() const;
	const std::string& text() const;

private:
	Numeric code_;
	std::string params_;
	std::string text_;
};

#endif
