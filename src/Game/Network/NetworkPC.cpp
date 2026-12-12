#include <stdio.h>
#include <stdlib.h>
#include <winsock.h>

#include "NetworkPC.h"

// Android's CNetworkPC is all stubs: PC's bodies are WinSock 1.1, from the asm.

bool CNetworkPC::sm_network_up;

CNetworkPC::CNetworkPC()
{
}

CNetworkPC::~CNetworkPC()
{
}

void CNetworkPC::SetNetworkUp(bool val)
{
    sm_network_up = val;
}

bool CNetworkPC::IsNetworkUp()
{
    return sm_network_up;
}

bool CNetworkPC::InitNetwork()
{
    WSADATA wsaData;

    printf("Starting WinSock API...\n");
    if (WSAStartup(MAKEWORD(1, 1), &wsaData) != 0)
    {
        printf("No usable WINSOCK.DLL found\n");
        exit(1);
    }
    if (LOBYTE(wsaData.wVersion) != 1 && HIBYTE(wsaData.wVersion) != 1)
    {
        printf("WINSOCK.DLL does not support version 1.1\n");
        WSACleanup();
        exit(1);
    }
    sm_network_up = true;
    return true;
}

int CNetworkPC::_CheckError()
{
    return WSAGetLastError();
}

bool CNetworkPC::ShutdownNetwork()
{
    return true;
}

unsigned int CNetworkPC::Connect(unsigned int port, char *host)
{
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in addr;

    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = inet_addr(host);
    if (connect(s, (sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR)
        return 0;
    // a SOCKET is pointer-wide in a 64-bit build, but Windows' handles only use the low 32 bits, so the interface's
    // unsigned int keeps it whole (#4471)
    return (unsigned int)s;
}

unsigned int CNetworkPC::Disconnect(int socket_id)
{
    closesocket(socket_id);
    return 1;
}

int CNetworkPC::SendBytes(int socket_id, void *buffer, long unsigned int size)
{
    int sent = send(socket_id, (char *)buffer, size, 0);
    if (sent == SOCKET_ERROR)
        return 0;
    return sent;
}

int CNetworkPC::RecvBytes(int socket_id, void *buffer, long unsigned int size)
{
    int left = size;
    int received = 0;

    while (left > 0)
    {
        received = recv(socket_id, (char *)buffer, left, 0);
        // an error is returned as it is; a closed connection ends the loop
        if (received < 0)
            return received;
        if (received == 0)
            break;
        left -= received;
        buffer = (char *)buffer + received;
    }
    return received;
}
