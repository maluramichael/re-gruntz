# gruntz-lobby unter Linux ohne CMake: make -C lobby_server (braucht g++ oder clang++ mit C++17). CXXFLAGS und LDFLAGS
# von außen werden ergänzt (das Container-Image baut mit -static, lobby_server/Dockerfile).
CXX ?= g++
CXXFLAGS ?= -O2
override CXXFLAGS += -std=c++17 -Wall -Wextra -Werror -I../engine
SRC = main.cpp ../engine/net/lobby.cpp ../engine/net/lobby_protocol.cpp
HDR = ../engine/net/lobby.h ../engine/net/lobby_protocol.h ../engine/net/wire.h

gruntz-lobby: $(SRC) $(HDR)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $(SRC)

clean:
	rm -f gruntz-lobby

.PHONY: clean
