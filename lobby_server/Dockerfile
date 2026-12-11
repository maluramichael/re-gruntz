# gruntz-lobby als Container (docs/module-netz.md "Lobby-Server"). Baukontext ist die Wurzel des Repos (siehe
# compose.yaml), gebraucht werden nur lobby_server/, engine/net/ und CMakeLists.txt (.dockerignore lässt nur das durch).
# Der Lobby-Kern kommt aus anvil, auf demselben Tag wie im CMake-Bau.
#
# Laufstufe: das gemeinsame Base-Image der Lobby-Server (Projekt game-master-server, Karte #3792); ohne es lokal bauen:
# docker build --build-arg BASE=scratch -f lobby_server/Dockerfile .
ARG BASE=game-master-base:1

# Baustufe: Alpine (musl), vollständig statisch gelinkt und gestrippt. In die Laufstufe kommt nur diese eine Datei.
FROM alpine:3.21 AS build
RUN apk add --no-cache g++ make git
WORKDIR /src
COPY engine/net engine/net
COPY CMakeLists.txt ./
RUN tag=$(sed -n 's/^FetchContent_Declare(anvil .*GIT_TAG \(v[0-9.]*\)).*/\1/p' CMakeLists.txt) && test -n "$tag" \
 && git clone -q --depth 1 --branch "$tag" https://github.com/maluramichael/anvil.git /anvil
COPY lobby_server lobby_server
RUN make -C lobby_server ANVIL=/anvil CXXFLAGS="-Os -ffunction-sections -fdata-sections" LDFLAGS="-static -Wl,--gc-sections -s" \
 && ./lobby_server/gruntz-lobby -help > /dev/null

FROM ${BASE}
COPY --from=build /src/lobby_server/gruntz-lobby /gruntz-lobby
USER 65534:65534
EXPOSE 26201/udp
# Einstellung per Umgebung (alles optional, Vorgaben stehen in lobby_server/main.cpp): GRUNTZ_LOBBY_PORT, _BIND, _EXPIRY,
# _MAX_SESSIONS, _MAX_PER_ADDRESS, _RATE, _BURST, _STATUS, _LOG_ADDRESSES.
ENV GRUNTZ_LOBBY_PORT=26201 GRUNTZ_LOBBY_STATUS=300
# Ohne Shell: das Programm prüft sich selbst (eine Listenanfrage an 127.0.0.1, Antwort binnen 2 s).
HEALTHCHECK --interval=30s --timeout=5s --start-period=5s --retries=3 CMD ["/gruntz-lobby", "-health"]
ENTRYPOINT ["/gruntz-lobby"]
