#pragma once

#include <vector>
#include <unistd.h>
#include <string>

//网络库底层的缓冲区定义
class Buffer
{
    public:
        static const size_t kCheapPrepend = 8;
        static const size_t kInitialSize = 1024;

        explicit Buffer(size_t initialSize = kInitialSize)
            : buffer_(kCheapPrepend + initialSize)
            , readerIndex_(kCheapPrepend)
            , writerIndex_(kCheapPrepend)
        {}

        size_t readableBytes() const
        {
            return writerIndex_ - readerIndex_;
        }

        size_t writeableBytes() const
        {
            return buffer_.size() - writerIndex_;
        }

        size_t prependableBytes() const
        {
            return readerIndex_;
        }

        const char* peek() const
        {
            return begin() + readerIndex_; //返回缓冲区中可读数据的起始地址
        }

        //onMessage string -> buffer 
        void retrieve(size_t len)
        {
            if (len < readableBytes())
            {
                readerIndex_ += len; //应用只读取了可读缓冲区数据的一部分（len长度），还剩下readerIndex_+len -> writerIndex长度的数据没有读取
            }
            else //len == readableBytes()
            {
                retrieveAll();
            }
        }

        void retrieveAll()
        {
            readerIndex_ = writerIndex_ = kCheapPrepend;
        }

        //把onMessage函数上报的buffer数据转成string类型的数据并返回
        std::string retrieveAllAsString()
        {
            return retrieveAsString(readableBytes());
        }

        std::string retrieveAsString(size_t len)
        {
            std::string result(peek(), len);
            retrieve(len); //在上述操作读取完数据之后，对缓冲区进行重置(复位操作)
            return result;
        }

        void ensureWriterableBytes(size_t len) //确定写空间是大于等于读入数据的长度
        {
            if (writeableBytes() < len)
            {
                makeSpace(len); //扩容函数
            }
        }

        void append(const char *data, size_t len)
        {
            ensureWriterableBytes(len);
            std::copy(data, data + len, beginWriter()); //将data中的数据(data->data+len的数据)写到数据缓冲区中（可写的数据缓冲区）
            writerIndex_ += len;
        }

        //从fd上读取数据
        ssize_t readFd(int fd, int* saveErrno);
        //通过fd发送数据
        ssize_t writeFd(int fd, int* saveErrno);
    private:
        char* begin()
        {
            return &*buffer_.begin(); //vector底层数组首元素的地址， 即数组的起始地址
        }

        const char* begin() const
        {
            return &*buffer_.begin(); //常对象调用的方法
        }

        char* beginWriter()
        {
            return begin() + writerIndex_;
        }

        const char* beginWriter() const //常对象调用的常方法
        {
            return begin() + writerIndex_;
        }

        void makeSpace(size_t len)
        {
            if (writeableBytes() + prependableBytes() < len + kCheapPrepend)
            {
                buffer_.resize(writerIndex_ + len);
            }
            else
            {
                size_t readable = readableBytes();
                std::copy(begin() + readerIndex_, begin() + writerIndex_, begin() + kCheapPrepend);
                readerIndex_ = kCheapPrepend;
                writerIndex_ = readerIndex_ + readable;
            }
        }

        std::vector<char> buffer_;
        size_t readerIndex_;
        size_t writerIndex_;
};