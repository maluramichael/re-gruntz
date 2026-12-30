# gruntz-lobby unter Linux ohne CMake (Dockerfile): make -C lobby_server. Der Serverrahmen kommt aus anvil (ANVIL=<Checkout>, gemeinsamer
# Lobby-Kern, Handbuch 40). Das Dockerfile gibt CXXFLAGS="-Os ..." und LDFLAGS="-static ..." mit; ohne Angaben baut es
# normal und dynamisch.
CXX ?= g++
CXXFLAGS ?= -O2
ANVIL ?= ../.local/build/_deps/anvil-src
override CXXFLAGS += -std=c++17 -Wall -Wextra -Werror -I../engine -I$(ANVIL)/include
SRC = main.cpp ../engine/net/lobby.cpp $(ANVIL)/src/lobby_server.cpp
HDR = ../engine/net/address.h ../engine/net/lobby.h ../engine/net/lobby_protocol.h ../engine/net/wire.h $(ANVIL)/include/re/lobby.h \
      $(ANVIL)/include/re/lobby_protocol.h $(ANVIL)/include/re/lobby_server.h $(ANVIL)/include/re/wire.h

gruntz-lobby: $(SRC) $(HDR)
	$(CXX) $(CXXFLAGS) -o $@ $(SRC) $(LDFLAGS)

clean:
	rm -f gruntz-lobby

.PHONY: clean
