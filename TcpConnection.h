#pragma once

#include "noncopyable.h"
#include "InetAddress.h"
#include "TcpServer.h"
#include "Buffer.h"
#include "TimeStamp.h"

#include <memory>
#include <string>

class EventLoop;
class Socket;
class Channel;

/**
 * TcpServer通过acceptor拿到新用户连接的connfd
 * Tcpconnection给channle设置回调注册到poller
 * poller监听时间发生后，执行channel的回调操作
 */
class TcpConnection : noncopyable,
                    public std::enable_shared_from_this<TcpConnection>
{
    public:
        TcpConnection(EventLoop* loop,
                    const std::string name,
                    int sockfd,
                    const InetAddress localAddr,
                    const InetAddress peerAddr);
        ~TcpConnection();

        EventLoop* getLoop() const {return loop_; }
        const std::string& name() const {return name_; }
        const InetAddress& localAddress() const { return localAddr_; }
        const InetAddress& peerAddress() const { return peerAddr_; }
        
        bool connected() const { return state_ == kConnected; }

        //发送数据
        void send(const std::string& buf);
        //关闭连接
        void shutdown();

        void setConnectionCallback(const ConnectionCallback& cb)
        {
            connectionCallback_ = cb;
        }

        void setMessageCallback(const MessageCallback& cb)
        {
            messageCallback_ = cb;
        }

        void setWriteCompleteCallback(const WriteCompleteCallback& cb)
        {
            writeCompleteCallback_ = cb;
        }

        void setHighWaterMarkCallback(const HighWaterMarkCallback& cb)
        {
            highWaterMarkCallback_ = cb;
        }

        void setCloseCallback(const CloseCallback& cb)
        {
            closeCallback_ = cb;
        }

        //连接建立
        void connectEstablished();
        //连接销毁
        void connectDestory();
    private:
        enum StateE {kDisconnected, kConnected, kConnecting, kDisconnecting};

        void setState(StateE state) {state_ = state; }

        void handleRead(TimeStamp receieveTime);
        void handleWrite();
        void handleClose();
        void handleError();

        void sendInLoop(const void* message, size_t len);
        void shutdownInLoop();

        EventLoop* loop_; // 是subloop而不是mainloop
        const std::string name_;
        std::atomic_int state_;
        bool reading_;

        std::unique_ptr<Socket> socket_;
        std::unique_ptr<Channel> channel_;

        const InetAddress localAddr_;
        const InetAddress peerAddr_;

        ConnectionCallback connectionCallback_; 
        MessageCallback messageCallback_; 
        CloseCallback closeCallback_; 
        WriteCompleteCallback writeCompleteCallback_;
        HighWaterMarkCallback highWaterMarkCallback_;

        size_t highWaterMark_;

        Buffer inputBuffer_; //接收数据的缓冲区
        Buffer outputBuffer_; //发送数据的缓冲区
    };