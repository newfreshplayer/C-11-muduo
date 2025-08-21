#include "TcpConnection.h"
#include "Logger.h"
#include "Channel.h"
#include "EventLoop.h"
#include "Socket.h"

#include <functional>
#include <errno.h>

static EventLoop* CheckNotNull(EventLoop* loop)
{
    if (loop == nullptr)
    {
        LOG_FATAL("%s:%s:%d TcpConnection loop is null. \n", __FILE__, __FUNCTION__, __LINE__);
    }
    
    return loop;
}

TcpConnection::TcpConnection(EventLoop* loop,
                const std::string nameArgs,
                int sockfd,
                const InetAddress localAddr,
                const InetAddress peerAddr)
    : loop_(CheckNotNull(loop))
    , name_(nameArgs)
    , state_(kConnecting)
    , reading_(true)
    , socket_(new Socket(sockfd))
    , channel_(new Channel(loop, sockfd))
    , localAddr_(localAddr)
    , peerAddr_(peerAddr)
    , highWaterMark_(64*1024*1024) //64M
{   
    //给channel设置相应的回调函数，poller给channel通知感兴趣的事件发生了，channel会执行相应的回调操作函数
    channel_->setReadCallback(
        std::bind(&TcpConnection::handleRead, this, std::placeholders::_1)
    );
    channel_->setWriteCallback(
        std::bind(&TcpConnection::handleWrite, this)
    );
    channel_->setCloseCallback(
        std::bind(&TcpConnection::handleClose, this)
    );
    channel_->setErrorCallback(
        std::bind(&TcpConnection::handleError, this)
    );
    LOG_INFO("TcpConnection::ctor[%s] at fd:%d \n", name_.c_str(), sockfd);
    socket_->setKeepAlive(true);
}

TcpConnection::~TcpConnection()
{
    LOG_INFO("TcpConnection::dtor[%s] at fd=%d state=%d", name_.c_str(), channel_->fd(), (int)state_);
}

void TcpConnection::handleRead(TimeStamp receieveTime)
{
    int saveErrno = 0;
    ssize_t n = inputBuffer_.readFd(channel_->fd(), &saveErrno);
    if (n > 0)
    {
        //已建立连接的用户有可读的时间发生了，调入用户传入的回调操作
        messageCallback_(*shared_from_this(), &inputBuffer_, receieveTime);
    }
    else if (n == 0)
    {
        handleClose();
    }
    else
    {
        errno = saveErrno;
        LOG_ERROR("TcpConnection::handleRead.");
        handleError();
    }
}

void TcpConnection::handleWrite()
{
    if (channel_->isWriting())
    {
        int saveErrno = 0;
        ssize_t n = outputBuffer_.writeFd(channel_->fd(), &saveErrno);
        if (n > 0)
        {
            outputBuffer_.retrieve(n);
            if (outputBuffer_.readableBytes() == 0)
            {
                channel_->disableWriting();
                if (writeCompleteCallback_)
                {
                    //唤醒loop_对应的thread线程，执行回调
                    loop_->queueInLoop(
                        std::bind(
                            [](const std::shared_ptr<TcpConnection>& self,
                            const std::function<void(const TcpConnection&)>& cb)
                            {
                                cb(*self);            // 在回调里解引用
                            },
                            shared_from_this(),       // 第一个实参
                            writeCompleteCallback_             // 第二个实参
                        )
                    );
                    //loop_->queueInLoop(std::bind(writeCompleteCallback_, shared_from_this()));
                }
                if (state_ == kDisconnecting)
                {
                    shutdownInLoop();
                }
            }
        }
        else
        {
            LOG_ERROR("TcpConnection::handleWrite.");
        }
    }
    else
    {
        LOG_ERROR("TcpConnection fd=%d is done, no more writing \n", channel_->fd());
    }
}

void TcpConnection::handleClose()
{
    LOG_INFO("fd=%d, state=%d \n", channel_->fd(), (int)state_);
    setState(kDisconnected);
    channel_->disableAll();

    TcpConnectionPtr connPtr(shared_from_this());
    connectionCallback_(*connPtr); // 执行连接关闭的回调
    closeCallback_(connPtr); // 关闭连接的回调
}

void TcpConnection::handleError()
{
    int optval;
    socklen_t optlen = sizeof optval;
    int err = 0;
    if(::getsockopt(channel_->fd(), SOL_SOCKET, SO_ERROR, &optval, &optlen) < 0)
    {
        err = errno;
    }
    else
    {
        err = optval;
    }
    LOG_ERROR("TcpConnection::handleError name:%s - SO_ERROR:%d \n", name_.c_str(), err);
}

//发送数据
void TcpConnection::send(const std::string& buf)
{
    if (state_ == kConnected)
    {
        if (loop_->isInLoopThread())
        {
            sendInLoop(buf.c_str(), buf.size());
        }
        else
        {
            loop_->runInLoop(std::bind(&TcpConnection::sendInLoop, this, buf.c_str(), buf.size()));
        }
    }
}

/**
 * 发送数据应用写得快，而内核发送数据慢，需要将待发送的数据写入缓冲区，而且设置水位回调防止发送过快
 */
void TcpConnection::sendInLoop(const void* data, size_t len)
{
    ssize_t nwrote = 0; //已经发送完的数据长度
    size_t remaining = 0; //没发送完的数据
    bool faultError = false; // 错误标识符，是否有发送错误

    //之前调用过该connection的shutdown，不能再进行发送
    if (state_ == kDisconnected)
    {
        LOG_ERROR("disconnected giveup writing!");
        return;
    }

    //channel第一次开始写数据，而且缓冲区没有待发送数据
    if (!channel_->isWriting() && outputBuffer_.readableBytes() == 0)
    {
        nwrote = ::write(channel_->fd(), data, len); //获取已经发送的数据长度
        if (nwrote >= 0)
        {
            remaining = len - nwrote;
            if (remaining == 0 && writeCompleteCallback_)
            {
                //当数据已经全部发送完成后，就不用再给channel设置epollout事件了
                loop_->queueInLoop(
                    std::bind(
                        [](const std::shared_ptr<TcpConnection>& self, const std::function<void(const TcpConnection&)>& cb)
                        {
                            cb(*self);
                        }, shared_from_this(), writeCompleteCallback_
                    )
                );
            }
        }
        else
        {
            nwrote = 0;
            if (errno != EWOULDBLOCK)
            {
                LOG_ERROR("TcpConnection::sendInLoop");
                if (errno == EPIPE || errno == ECONNRESET) //表示对端重新连接了或者连接重置 SIGPIPE RESET
                {
                    faultError = true;
                }
            }

        }
    }

    //说明当前这一次write并没有把数据全部发送出去，剩余的数据需要全部保存到缓冲区中，然后给channel
    //注册epollout事件， poller发现tcp的发送缓冲区有空间(有数据没有发送完成)，会通知相应的sock-channel调用handlewrite回调方法
    //即Tcpconnection的handlewrite方法，把发送缓冲区数据全部发送完成
    if(!faultError && remaining > 0)
    {
        //目前发送缓冲区剩余的待发送数据的长度
        size_t oldLen = outputBuffer_.readableBytes();
        if (oldLen + remaining >= highWaterMark_ && oldLen < highWaterMark_
        && highWaterMarkCallback_)
        {
            //loop_->queueInLoop(std::bind(highWaterMarkCallback_, shared_from_this(), oldLen+remaining));
            loop_->queueInLoop(
                std::bind(
                    [](const std::shared_ptr<TcpConnection>& self, 
                        const std::function<void(const TcpConnection&, size_t)>& cb,
                    size_t len)
                    {
                        cb(*self, len);
                    },
                    shared_from_this(), highWaterMarkCallback_, oldLen+remaining
                )
            );
        }

        outputBuffer_.append((char*)data + nwrote, remaining);
        if (channel_->isWriting())
        {
            channel_->enableWriting(); //注册channel的写事件，否则poller不会给channel通知epollout
        }
    }
}

//连接建立
void TcpConnection::connectEstablished()
{
    setState(kConnected);
    channel_->tie(shared_from_this());
    channel_->enableReading(); //向poller注册channel的epollin事件

    //新连接建立，执行回调
    connectionCallback_(*shared_from_this());
}

//连接销毁
void TcpConnection::connectDestory()
{
    if (state_ == kConnected)
    {
        setState(kDisconnected);
        channel_->disableAll(); //把channel所有感兴趣的时间从epoll中delete
        connectionCallback_(*shared_from_this());
    }
    channel_->remove(); //把channel从poller中删除
}

void TcpConnection::shutdown()
{
    if(state_ == kConnected)
    {
        setState(kDisconnecting);
        loop_->runInLoop(std::bind(&TcpConnection::shutdownInLoop, this));
    }
}

void TcpConnection::shutdownInLoop()
{
    if (!channel_->isWriting()) //说明outputbuff中的缓冲数据已经全部发送完成
    {
        socket_->shutdownWrite(); //关闭写端
    }
}