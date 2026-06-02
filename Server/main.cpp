// TODO: Harden this bootstrap server by adding error handling for WSAStartup,
// socket, bind, listen, accept, recv, and send.

// TODO: Add clean shutdown behavior, including closing sockets and calling
// WSACleanup() before exit.

// TODO: Replace hardcoded literals with named constants for port, backlog, and
// default response text.

// TODO: Split socket setup and client handling into helper functions so main()
// stays focused on orchestration.

// TODO: Improve development logging for startup, connection lifecycle, and
// failure cases.

// TODO: Evolve this TCP prototype into the real sync service bootstrap rather
// than leaving it as a throwaway spike.

// TODO: Add a server build setup, preferably CMake, including Winsock linkage.

// TODO: Replace one-shot TCP request/response behavior with persistent
// WebSocket connections.

// TODO: Define JSON message types for join, stateSnapshot, hostIntent,
// stateUpdate, timePing, and error messages.

// TODO: Implement an in-memory room model with canonical playback state:
// sourceType, sourceRef, epoch, isPlaying, anchorWallTime, and anchorMediaTime.

// TODO: Enforce host authority and ignore stale updates by using epoch/version
// checks.

// TODO: Add message size limits, idle room cleanup, and structured logs.

// TODO: Build a minimal web client for room join, role selection, source
// selection, and synchronized playback controls.

// TODO: Start with a stub player adapter so sync can be tested before YouTube
// or Plex integration.

// TODO: Add the YouTube adapter and drift-correction loop after the stub
// player milestone is working.

// TODO: Add the Plex adapter behind a feature flag after the Plex product rules
// are finalized.

// TODO: Finalize key product decisions: shared-vs-matched Plex libraries,
// guest seek permissions, MVP room size cap, and anonymous-vs-account rooms.

#include <winsock2.h> // Windows socket api
#include <iostream>

int main()
{
    // Start the Windows socket API.
    WSADATA wsa{};
    WSAStartup(MAKEWORD(2, 2), &wsa);

    // Create a TCP socket and bind it to port 3001 on this machine.
    SOCKET server = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(3001);
    addr.sin_addr.s_addr = INADDR_ANY;

    // Attach the socket to the address, then start waiting for clients.
    bind(server, (sockaddr*)&addr, sizeof(addr));
    listen(server, 1);
    std::cout << "TCP server on port 3001\n";

    while (true)
    {
        // Wait here until a client connects.
        SOCKET client = accept(server, nullptr, nullptr);

        // Read up to 1023 bytes so there is still room for a null terminator.
        char buffer[1024]{};
        int bytes = recv(client, buffer, sizeof(buffer) - 1, 0);
        if (bytes > 0)
        {
            // Print the message and send back a tiny response.
            std::cout << "client: " << buffer << '\n';
            send(client, "hello from server\n", 18, 0);
        }

        // Close this client connection and go back to waiting.
        closesocket(client);
    }
}
