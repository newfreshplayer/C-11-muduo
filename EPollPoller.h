#pragma once

#include "Poller.h"
#include "TimeStamp.h"

#include <vector>
#include <sys/epoll.h>

class Channel;
/**
 * epoll的使用
 * epoll_create
 * epoll_ctl  add/mod/del
 * epoll_wait
 */
class EPollPoller : public Poller
{
    public:
        EPollPoller(EventLoop* loop);
        ~EPollPoller() override;
        //重写基类Poller的抽象方法
        TimeStamp poll(int timeoutMs, ChannelList * activeChannels) override;
        void updateChannel (Channel* channels) override;
        void removeChannel(Channel* channels) override;

    private:
    static const int kInitEventListSize = 16;
    using EventList = std::vector<epoll_event>;
    //重写活跃的连接
    void fillActiveChannels(int numEvents, ChannelList *activeChannels) const;
    //更新channel通道
    void update(int operation, Channel* channel);

    int epollfd_;
    EventList events_;

};