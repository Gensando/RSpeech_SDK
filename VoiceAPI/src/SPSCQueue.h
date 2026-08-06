#ifndef VOICEAPI_SPSQUEUE_H
#define VOICEAPI_SPSQUEUE_H

#include <array>
#include <atomic>
#include <optional>
#include <semaphore>

namespace VoiceAPI
{
    enum class SPSCQueueMode
    {
        NonBlocking,
        ReadBlocking
    };

    template <typename T, size_t Capacity, SPSCQueueMode Mode = SPSCQueueMode::ReadBlocking>
    class SPSCQueue
    {
        static_assert((Capacity & (Capacity - 1)) == 0 && Capacity > 0, "Capacity should be a power of 2");

        template <typename, size_t, SPSCQueueMode>
        friend class SPSCQueueProxy;

    public:
        bool TryPush(T&& object)
        {
            return TryPushImpl(std::move(object));
        }

        bool TryPush(const T& object)
        {
            return TryPushImpl(object);
        }

        std::optional<T> TryPop()
        {
            do
            {
                if (_terminated.load(std::memory_order_acquire))
                {
                    return std::nullopt;
                }

                const auto writeIndex = _writeIndex.load(std::memory_order_acquire);
                const auto readIndex = _readIndex.load(std::memory_order_relaxed);

                if (readIndex != writeIndex)
                {
                    auto& slot = _buffer[readIndex & (Capacity - 1)];

                    auto object = std::move(*slot);

                    slot.reset();

                    _readIndex.store(readIndex + 1, std::memory_order_release);
                    return object;
                }

                if constexpr (Mode == SPSCQueueMode::ReadBlocking)
                {
                    _readSleepSignal.acquire();
                }
            }
            while (Mode == SPSCQueueMode::ReadBlocking);
            return std::nullopt;
        }

        void Terminate()
        {
            _terminated.store(true, std::memory_order_release);

            if constexpr (Mode == SPSCQueueMode::ReadBlocking)
            {
                _readSleepSignal.release();
            }
        }

        [[nodiscard]] size_t Count() const
        {
            const auto writeIndex = _writeIndex.load(std::memory_order_acquire);
            const auto readIndex = _readIndex.load(std::memory_order_acquire);

            if (writeIndex < readIndex)
            {
                return 0;
            }

            return writeIndex - readIndex;
        }

    private:
        template <typename U>
        bool TryPushImpl(U&& object)
        {
            const auto readIndex = _readIndex.load(std::memory_order_acquire);
            const auto writeIndex = _writeIndex.load(std::memory_order_relaxed);

            if (writeIndex - readIndex == Capacity)
            {
                return false;
            }
            _buffer[writeIndex & (Capacity - 1)] = std::forward<U>(object);
            _writeIndex.store(writeIndex + 1, std::memory_order_release);
            if constexpr (Mode == SPSCQueueMode::ReadBlocking)
            {
                _readSleepSignal.release();
            }
            return true;
        }


        SPSCQueue() = default;
        ~SPSCQueue() noexcept = default;
        SPSCQueue(const SPSCQueue& other) = default;
        SPSCQueue(SPSCQueue&& other) noexcept = default;
        SPSCQueue& operator=(const SPSCQueue& other) = default;
        SPSCQueue& operator=(SPSCQueue&& other) noexcept = default;

    private:
        alignas(64) std::atomic<size_t> _readIndex{0};
        alignas(64) std::atomic<size_t> _writeIndex{0};


        std::array<std::optional<T>, Capacity> _buffer;
        std::atomic<bool> _terminated{false};
        std::binary_semaphore _readSleepSignal{0};
    };
}

#endif //VOICEAPI_SPSQUEUE_H
