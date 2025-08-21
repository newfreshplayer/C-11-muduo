#include "InetAddress.h"

#include <strings.h>
#include <string.h>

InetAddress::InetAddress(uint16_t port, std::string ip)
{
    bzero(&addr_, sizeof addr_);
    addr_.sin_family = AF_INET;
    addr_.sin_port = htons(port);
    addr_.sin_addr.s_addr = inet_addr(ip.c_str());

}

std::string InetAddress::toIp() const
{
    //addr_中读出ip地址，并将传输前的的小端的本地字节序转换的网络字节序转换为当前端的网络字节序；
    //AF_INET是IPV4的地址家族；
    char buf[64] = {0};
    ::inet_ntop(AF_INET, &addr_.sin_addr, buf, sizeof buf);
    return buf;

}

std::string InetAddress::toIpPort() const
{
    //输出IP+PORT的形式
    char buf[64] = {0};
    ::inet_ntop(AF_INET, &addr_.sin_addr, buf, sizeof buf);
    size_t end = strlen(buf);//IP的有效长度
    uint16_t port = ntohs(addr_.sin_port);
    sprintf(buf+end, ":%u", port);
    return buf;
}

uint16_t InetAddress::toPort() const
{
    return ntohs(addr_.sin_port);
}

#include <iostream>

int main()
{
    InetAddress addr(22);
    std::cout << addr.toIpPort() << std::endl;
    return 0;
}