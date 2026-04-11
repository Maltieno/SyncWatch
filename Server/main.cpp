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
