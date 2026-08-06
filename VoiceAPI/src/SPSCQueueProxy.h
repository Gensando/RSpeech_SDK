#ifndef VOICEAPI_SPSCQUEUEWRITER_H
#define VOICEAPI_SPSCQUEUEWRITER_H

#include <SPSCQueue.h>
#include <deque>
#include <thread>

namespace VoiceAPI
{
    template <typename T, size_t Capacity, SPSCQueueMode Mode = SPSCQueueMode::ReadBlocking>
    class SPSCQueueProxy
    {
    public:
        void Push(T&& object)
        {
            PushImpl(std::move(object));
        }

        void Push(const T& object)
        {
            PushImpl(object);
        }

        std::optional<T> TryPop()
        {
            return _queue.TryPop();
        }

        void Drip()
        {
            while (!_spilloverBuffer.empty())
            {
                if (_queue.TryPush(std::move(_spilloverBuffer.front())))
                {
                    _spilloverBuffer.pop_front();
                }
                else
                {
                    break;
                }
            }
        }

        [[nodiscard]] size_t SpilloverSize() const
        {
            return _spilloverBuffer.size();
        }

        [[nodiscard]] bool HasSpillover() const
        {
            return !_spilloverBuffer.empty();
        }

        void Clear()
        {
            _spilloverBuffer.clear();
        }

        void Terminate()
        {
            _queue.Terminate();
        }

        SPSCQueueProxy() = default;
        ~SPSCQueueProxy() noexcept = default;
        SPSCQueueProxy(const SPSCQueueProxy&) = delete;
        SPSCQueueProxy& operator=(const SPSCQueueProxy&) = delete;
        SPSCQueueProxy(SPSCQueueProxy&&) noexcept = default;
        SPSCQueueProxy& operator=(SPSCQueueProxy&&) noexcept = default;

    private:
        template <typename U>
        void PushImpl(U&& object)
        {
            Drip();

            if (!_spilloverBuffer.empty())
            {
                _spilloverBuffer.push_back(std::forward<U>(object));
                return;
            }

            if (!_queue.TryPush(std::forward<U>(object)))
            {
                _spilloverBuffer.push_back(std::forward<U>(object));
            }
        }

    private:
        SPSCQueue<T, Capacity, Mode> _queue;
        std::deque<T> _spilloverBuffer;
        std::thread::id _producerThreadId;
    };
} // VoiceAPI

#endif //VOICEAPI_SPSCQUEUEWRITER_H
