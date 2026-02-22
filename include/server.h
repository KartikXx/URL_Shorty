#ifndef SERVER_H
#define SERVER_H

#include "shortener.h"

int server_run(const char* host, int port, Shortener* shortener);

#endif