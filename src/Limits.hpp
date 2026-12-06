#ifndef LIMITS_HPP
#define LIMITS_HPP

#include <cstddef>
#include <ctime>

namespace limits
{

const char* const SERVER_NAME = "ircserv";
const char* const SERVER_VERSION = "ircserv-1.0";

const std::size_t MAX_LINE = 512;
const std::size_t MAX_PARAMS = 15;
const std::size_t NICKLEN = 30;
const std::size_t USERLEN = 10;
const std::size_t CHANNELLEN = 50;
const std::size_t TOPICLEN = 390;
const std::size_t CHANLIMIT = 20;

const std::size_t RECV_CHUNK = 4096;
const std::size_t SENDQ_MAX = 2 * 1024 * 1024;
const std::size_t MAX_CLIENTS = 1000;
const int POLL_TIMEOUT_MS = 1000;
const std::time_t CLOSE_FLUSH_SECONDS = 5;
const std::time_t SHUTDOWN_FLUSH_SECONDS = 2;

const std::size_t LOG_QUEUE_MAX = 64 * 1024;
const std::size_t LOG_CHUNK = 512;

const std::time_t REG_TIMEOUT = 120;
const std::time_t PING_IDLE = 180;
const std::time_t PING_TIMEOUT = 120;

const unsigned FLOOD_RATE = 10;
const unsigned FLOOD_BURST = 40;

}

#endif
