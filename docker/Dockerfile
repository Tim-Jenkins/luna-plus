# The LUNA servers on Linux (#12, docs/linux.md): built with clang, connecting to SQL Server
# through Microsoft's ODBC Driver 18. Building this image accepts that driver's licence
# (ACCEPT_EULA=Y below). docker/compose.yaml runs one container per server.

FROM ubuntu:24.04 AS build
RUN apt-get update \
 && apt-get install -y --no-install-recommends clang lld cmake ninja-build unixodbc-dev libcurl4-openssl-dev \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
RUN cmake --preset linux \
 && cmake --build --preset linux-release --target DistributeServer AgentServer MapServer

FROM ubuntu:24.04
RUN apt-get update \
 && apt-get install -y --no-install-recommends ca-certificates curl \
 && curl -fsSL -o /tmp/microsoft.deb https://packages.microsoft.com/config/ubuntu/24.04/packages-microsoft-prod.deb \
 && dpkg -i /tmp/microsoft.deb && rm /tmp/microsoft.deb \
 && apt-get update \
 && ACCEPT_EULA=Y apt-get install -y --no-install-recommends msodbcsql18 unixodbc libcurl4t64 \
 && rm -rf /var/lib/apt/lists/*
COPY --from=build /src/build/linux/bin/DistributeServer /src/build/linux/bin/AgentServer /src/build/linux/bin/MapServer /src/build/linux/bin/*.so /opt/luna/bin/
COPY docker/entrypoint.sh /opt/luna/entrypoint.sh
# The server folder (serverset, ClientVerInfo.ver, System/...): mount it here. Logs go to its Log/.
WORKDIR /luna/server
ENTRYPOINT ["/opt/luna/entrypoint.sh"]
