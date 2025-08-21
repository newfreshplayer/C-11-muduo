#include "Buffer.h"

#include <errno.h>
#include <sys/uio.h>
#include <unistd.h>

/**
 * Poller在LT模式下从fd上读取数据
 * Buffer缓冲区是有大小的，但是从fd上读数据时，不知道tcp上数据最终的大小
 */
ssize_t Buffer::readFd(int fd, int* saveErrno)
{
    char extrabuf[65536] = {0}; // 栈上的内存空间 64k
    struct iovec vec[2];
    const size_t writable = writeableBytes(); 
    vec[0].iov_base = begin() + writerIndex_;
    vec[0].iov_len = writable;

    vec[1].iov_base = extrabuf;
    vec[1].iov_len = sizeof extrabuf;

    const int iovcnt = (writable < sizeof extrabuf) ? 2 : 1;
    const ssize_t n = ::readv(fd, vec, iovcnt); //readv system call: 可以在非连续的多块缓冲区中读取同一个fd的数据
    if ( n < 0)
    {
        *saveErrno = errno;
    }
    else if (n <= writable) //buffe的可写缓冲区已经够存储从fd读取的数据了
    {
        writerIndex_ += n;
    }
    else //extrabuf中已经写入了数据
    {
        writerIndex_ = buffer_.size();
        append(extrabuf, n - writable); //wrierIdexn开始写n - writeable大小的数据
    }
    return n;
}

ssize_t Buffer::writeFd(int fd, int* saveErrno)
{
    ssize_t n = ::write(fd, peek(), readableBytes());
    if (n < 0)
    {
        *saveErrno = errno;
    }
    return n;
}
