#include "AudioPlaybackEngine.h"
#include "Helpers.h"
#include "ISpeechEngine.h"
#include "AudioArchiveManager.h"
#include "Logger.h"

#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include <cstring>
#include <thread>
#include <algorithm>
#include <vector>
#include <tuple>
#include <filesystem>
#include <chrono>

using namespace std::literals::chrono_literals;

namespace VoiceAPI
{
    struct AudioPlaybackEngine::Impl
    {
        struct DataSource
        {
            ma_data_source_base base; // MUST be the very first member!
            ma_rb ringBuffer;
            std::vector<std::byte> rbMemory;
            Impl* parent = nullptr;
        };

        enum class InitStage
        {
            None = 0,
            Engine,
            RingBuffer,
            DataSource,
            Sound,
            Complete
        };

        ma_engine _maEngine;
        ma_sound _maSound;
        DataSource _maDataSource;
        ma_data_source_vtable _maDataSourceVtable;

        InitStage _initStage = InitStage::None;

        ma_data_converter _converter;
        bool _converterInitialized = false;
        uint32_t _lastSampleRate = 0;
        uint32_t _lastChannels = 0;

        bool _filtersInitialized = false;
        ma_hpf _hpf;
        ma_lpf _lpf;
        ma_peak2 _peak;

        // Fade-Out
        std::atomic<bool> _fadeRequested{false};
        std::atomic<int> _fadeFramesRemaining{0};
        int _totalFadeFrames{0};

        // Fade-In
        std::atomic<int> _fadeInFramesRemaining{0};
        int _totalFadeInFrames{0};

        void ApplyFadeIn(float* pcm, size_t numFrames)
        {
            int remaining = _fadeInFramesRemaining.load();
            if (remaining <= 0) return;

            for (size_t i = 0; i < numFrames; ++i)
            {
                if (remaining > 0)
                {
                    float multiplier = 1.0f - (static_cast<float>(remaining) / _totalFadeInFrames);
                    pcm[i * TARGET_CHANNELS] *= multiplier;
                    pcm[i * TARGET_CHANNELS + 1] *= multiplier;
                    remaining--;
                }
            }
            _fadeInFramesRemaining.store(remaining);
        }

        static void ApplyFadeOut(DataSource* pTTS, float* pcm, size_t numFrames)
        {
            if (numFrames == 0)
            {
                ma_rb_reset(&pTTS->ringBuffer);
                pTTS->parent->_fadeRequested.store(false);
            }
            else
            {
                int remaining = pTTS->parent->_fadeFramesRemaining.load();

                for (size_t i = 0; i < numFrames; ++i)
                {
                    if (remaining > 0)
                    {
                        float multiplier = static_cast<float>(remaining) / pTTS->parent->_totalFadeFrames;
                        pcm[i * TARGET_CHANNELS] *= multiplier;
                        pcm[i * TARGET_CHANNELS + 1] *= multiplier;
                        --remaining;
                    }
                    else
                    {
                        pcm[i * TARGET_CHANNELS] = 0.0f;
                        pcm[i * TARGET_CHANNELS + 1] = 0.0f;
                    }
                }

                pTTS->parent->_fadeFramesRemaining.store(remaining);

                if (remaining <= 0)
                {
                    ma_rb_reset(&pTTS->ringBuffer);
                    pTTS->parent->_fadeRequested.store(false);
                }
            }
        }

        static ma_result DataSourceRead(ma_data_source* pDataSource, void* pFramesOut, ma_uint64 frameCount, ma_uint64* pFramesRead)
        {
            auto pTTS = static_cast<DataSource*>(pDataSource);
            size_t bytesToRead = frameCount * AudioPlaybackEngine::BYTES_PER_FRAME;
            size_t totalBytesRead = 0;
            auto* pOut = static_cast<std::byte*>(pFramesOut);

            while (totalBytesRead < bytesToRead)
            {
                size_t bytesRemaining = bytesToRead - totalBytesRead;
                size_t bytesAcquired = bytesRemaining;
                void* pReadBuffer = nullptr;

                if (ma_rb_acquire_read(&pTTS->ringBuffer, &bytesAcquired, &pReadBuffer) == MA_SUCCESS && bytesAcquired > 0)
                {
                    memcpy(pOut + totalBytesRead, pReadBuffer, bytesAcquired);
                    ma_rb_commit_read(&pTTS->ringBuffer, bytesAcquired);
                    totalBytesRead += bytesAcquired;
                }
                else
                {
                    break;
                }
            }

            if (totalBytesRead < bytesToRead)
            {
                memset(pOut + totalBytesRead, 0, bytesToRead - totalBytesRead);
            }

            if (pTTS->parent && pTTS->parent->_fadeRequested.load())
            {
                ApplyFadeOut(pTTS, static_cast<float*>(pFramesOut), totalBytesRead / BYTES_PER_FRAME);
            }

            *pFramesRead = frameCount;
            return MA_SUCCESS;
        }

        static ma_result DataSourceDataFormat(ma_data_source* pDataSource, ma_format* pFormat, ma_uint32* pChannels, ma_uint32* pSampleRate, ma_channel* pChannelMap, size_t channelMapCap)
        {
            *pFormat = ma_format_f32;
            *pChannels = AudioPlaybackEngine::TARGET_CHANNELS;
            *pSampleRate = AudioPlaybackEngine::TARGET_SAMPLE_RATE;
            return MA_SUCCESS;
        }

        std::tuple<std::vector<float>, size_t> ConvertTo48K(const AudioData& mono24kPCM)
        {
            if (_initStage != InitStage::Complete) return {};

            if (_lastSampleRate != mono24kPCM.sampleRate || _lastChannels != mono24kPCM.channels)
            {
                if (_converterInitialized)
                {
                    ma_data_converter_uninit(&_converter, nullptr);
                }

                ma_data_converter_config conv_config = ma_data_converter_config_init_default();
                conv_config.formatIn = ma_format_f32;
                conv_config.formatOut = ma_format_f32;
                conv_config.channelsIn = mono24kPCM.channels;
                conv_config.channelsOut = AudioPlaybackEngine::TARGET_CHANNELS;
                conv_config.sampleRateIn = mono24kPCM.sampleRate;
                conv_config.sampleRateOut = AudioPlaybackEngine::TARGET_SAMPLE_RATE;

                ma_data_converter_init(&conv_config, nullptr, &_converter);

                _converterInitialized = true;
                _lastSampleRate = mono24kPCM.sampleRate;
                _lastChannels = mono24kPCM.channels;
            }

            ma_uint64 framesIn = mono24kPCM.pcmData.size() / mono24kPCM.channels;
            ma_uint64 framesOut = 0;

            ma_data_converter_get_expected_output_frame_count(&_converter, framesIn, &framesOut);

            std::vector<float> stereo48kPCM(framesOut * AudioPlaybackEngine::TARGET_CHANNELS);

            auto result = ma_data_converter_process_pcm_frames(&_converter, mono24kPCM.pcmData.data(), &framesIn, stereo48kPCM.data(), &framesOut);

            if (result == MA_SUCCESS)
            {
                return {stereo48kPCM, framesOut};
            }
            return {};
        }
    };

    AudioPlaybackEngine::AudioPlaybackEngine() : _impl(std::make_unique<Impl>())
    {
        _impl->_maDataSourceVtable = {
            Impl::DataSourceRead,
            nullptr, // onSeek (Not needed for streaming)
            Impl::DataSourceDataFormat,
            nullptr, // onGetCursor
            nullptr, // onGetLength
            nullptr, // onSetLooping
            0 // flags
        };
    }

    AudioPlaybackEngine::~AudioPlaybackEngine()
    {
        Cleanup();
    }

    bool AudioPlaybackEngine::Initialize() const
    {
        ma_engine_config engineConfig = ma_engine_config_init();
        engineConfig.channels = TARGET_CHANNELS;
        engineConfig.sampleRate = TARGET_SAMPLE_RATE;
        if (!MA_OK(ma_engine_init(&engineConfig, &_impl->_maEngine)))
        {
            Log<LogType::Critical>("Failed to initialize miniaudio engine.");
            Cleanup();
            return false;
        }
        _impl->_initStage = Impl::InitStage::Engine;

        size_t rbSizeInBytes = 5 * TARGET_SAMPLE_RATE * BYTES_PER_FRAME;
        _impl->_maDataSource.rbMemory.resize(rbSizeInBytes);
        if (!MA_OK(ma_rb_init(_impl->_maDataSource.rbMemory.size(), _impl->_maDataSource.rbMemory.data(), nullptr, &_impl->_maDataSource.ringBuffer)))
        {
            Log<LogType::Critical>("Failed to initialize miniaudio ring buffer.");
            Cleanup();
            return false;
        }
        _impl->_initStage = Impl::InitStage::RingBuffer;

        ma_data_source_config baseConfig = ma_data_source_config_init();
        baseConfig.vtable = &_impl->_maDataSourceVtable;
        _impl->_maDataSource.parent = _impl.get();

        if (!MA_OK(ma_data_source_init(&baseConfig, &_impl->_maDataSource.base)))
        {
            Log<LogType::Critical>("Failed to initialize miniaudio custom data source.");
            Cleanup();
            return false;
        }
        _impl->_initStage = Impl::InitStage::DataSource;

        if (!MA_OK(ma_sound_init_from_data_source(&_impl->_maEngine, &_impl->_maDataSource, 0, nullptr, &_impl->_maSound)))
        {
            Log<LogType::Critical>("Failed to initialize miniaudio sound from data source.");
            Cleanup();
            return false;
        }
        _impl->_initStage = Impl::InitStage::Sound;

        ma_hpf_config hpfConfig = ma_hpf_config_init(ma_format_f32, TARGET_CHANNELS, TARGET_SAMPLE_RATE, 85.0, 4);
        ma_lpf_config lpfConfig = ma_lpf_config_init(ma_format_f32, TARGET_CHANNELS, TARGET_SAMPLE_RATE, 13000.0, 4);
        ma_peak2_config peakConfig = ma_peak2_config_init(ma_format_f32, TARGET_CHANNELS, TARGET_SAMPLE_RATE, 2.5, 1.2, 3500.0);

        if (MA_OK(ma_hpf_init(&hpfConfig, nullptr, &_impl->_hpf)) &&
            MA_OK(ma_lpf_init(&lpfConfig, nullptr, &_impl->_lpf)) &&
            MA_OK(ma_peak2_init(&peakConfig, nullptr, &_impl->_peak)))
        {
            _impl->_filtersInitialized = true;
        }
        else
        {
            Log<LogType::Warn>("Failed to initialize DSP Filters.");
            _impl->_filtersInitialized = false;
        }

        if (!MA_OK(ma_sound_start(&_impl->_maSound)))
        {
            Log<LogType::Critical>("Failed to start miniaudio sound.");
            Cleanup();
            return false;
        }
        _impl->_initStage = Impl::InitStage::Complete;
        return true;
    }

    void AudioPlaybackEngine::Cleanup() const
    {
        if (!_impl) return;

        if (_impl->_initStage >= Impl::InitStage::Sound) ma_sound_uninit(&_impl->_maSound);
        if (_impl->_initStage >= Impl::InitStage::DataSource) ma_data_source_uninit(&_impl->_maDataSource.base);
        if (_impl->_initStage >= Impl::InitStage::RingBuffer) ma_rb_uninit(&_impl->_maDataSource.ringBuffer);
        if (_impl->_initStage >= Impl::InitStage::Engine) ma_engine_uninit(&_impl->_maEngine);
        if (_impl->_converterInitialized)
        {
            ma_data_converter_uninit(&_impl->_converter, nullptr);
            _impl->_converterInitialized = false;
        }

        if (_impl->_filtersInitialized)
        {
            ma_hpf_uninit(&_impl->_hpf, nullptr);
            ma_lpf_uninit(&_impl->_lpf, nullptr);
            ma_peak2_uninit(&_impl->_peak, nullptr);
            _impl->_filtersInitialized = false;
        }

        _impl->_maDataSource.rbMemory.clear();
        _impl->_initStage = Impl::InitStage::None;
    }

    void AudioPlaybackEngine::WriteToRingBuffer(const std::byte* data, size_t numBytes, const std::function<bool()>& shouldBreak) const
    {
        auto waitStart = std::chrono::steady_clock::now();

        // Waiting for fadeout to end inside DataSourceRead to prevent audio "pops"
        while (_impl->_fadeRequested.load())
        {
            if (std::chrono::steady_clock::now() - waitStart > 50ms)
            {
                ma_rb_reset(&_impl->_maDataSource.ringBuffer);
                _impl->_fadeRequested.store(false);
                break;
            }
            std::this_thread::sleep_for(1ms);
        }

        const std::byte* writePtr = data;
        int64_t bytesRemaining = static_cast<int64_t>(numBytes);

        while (bytesRemaining > 0 && !shouldBreak())
        {
            size_t bytes_to_write = bytesRemaining;
            void* pWriteBuffer;

            if (MA_OK(ma_rb_acquire_write(&_impl->_maDataSource.ringBuffer, &bytes_to_write, &pWriteBuffer)) && bytes_to_write > 0)
            {
                if (shouldBreak())
                {
                    ma_rb_commit_write(&_impl->_maDataSource.ringBuffer, 0);
                    break;
                }

                memcpy(pWriteBuffer, writePtr, bytes_to_write);
                ma_rb_commit_write(&_impl->_maDataSource.ringBuffer, bytes_to_write);

                writePtr += bytes_to_write;
                bytesRemaining -= static_cast<int64_t>(bytes_to_write);
            }
            else
            {
                std::this_thread::sleep_for(2ms);
            }
        }
    }

    void AudioPlaybackEngine::PushAudio(const AudioData& audioData, std::atomic<float>& activeTaskDuration, const std::function<bool()>& shouldBreak) const
    {
        PushAudioImpl(audioData, activeTaskDuration, shouldBreak);
    }

    void AudioPlaybackEngine::PushAudio(AudioData&& audioData, std::atomic<float>& activeTaskDuration, const std::function<bool()>& shouldBreak) const
    {
        PushAudioImpl(audioData, activeTaskDuration, shouldBreak);
    }

    template <typename T>
    void AudioPlaybackEngine::PushAudioImpl(T&& audioData, std::atomic<float>& activeTaskDuration, const std::function<bool()>& shouldBreak) const
    {
        if (!IsInitialized()) return;

        std::vector<float> processedPCM;

        if (audioData.sampleRate != TARGET_SAMPLE_RATE || audioData.channels != TARGET_CHANNELS)
        {
            auto [vec, _] = _impl->ConvertTo48K(audioData);
            processedPCM = std::move(vec);
        }
        else
        {
            processedPCM = std::forward<T>(audioData).pcmData;
        }

        ma_uint64 framesToProcess = processedPCM.size() / TARGET_CHANNELS;

        if (framesToProcess > 0)
        {
            ma_hpf_process_pcm_frames(&_impl->_hpf, processedPCM.data(), processedPCM.data(), framesToProcess);
            ma_lpf_process_pcm_frames(&_impl->_lpf, processedPCM.data(), processedPCM.data(), framesToProcess);
            ma_peak2_process_pcm_frames(&_impl->_peak, processedPCM.data(), processedPCM.data(), framesToProcess);
        }

        float chunkDuration = static_cast<float>(processedPCM.size()) / (TARGET_SAMPLE_RATE * TARGET_CHANNELS);
        float currentActive = activeTaskDuration.load();
        activeTaskDuration.store(std::max<float>(0.0f, currentActive - chunkDuration));

        _impl->ApplyFadeIn(processedPCM.data(), framesToProcess);

        WriteToRingBuffer(reinterpret_cast<const std::byte*>(processedPCM.data()), processedPCM.size() * sizeof(float), shouldBreak);
    }

    void AudioPlaybackEngine::PushAudioFileToRingBuffer(const std::string& filepathOrId, AudioArchiveManager* archiveManager, const std::function<bool()>& shouldBreak)
    {
        ma_decoder_config config = ma_decoder_config_init_default();
        config.format = ma_format_f32;
        config.channels = TARGET_CHANNELS;
        config.sampleRate = TARGET_SAMPLE_RATE;

        ma_decoder decoder;
        std::vector<std::byte> packedData;

        auto fsPath = std::filesystem::path(filepathOrId);
        auto fileName = fsPath.filename().generic_u8string(); // packed ID's are file names
        Log("Trying to play audio file: ", reinterpret_cast<const char*>(fileName.c_str()));
        if (archiveManager && archiveManager->GetPackedAudio(reinterpret_cast<const char*>(fileName.c_str()), packedData))
        {
            if (!MA_OK(ma_decoder_init_memory(packedData.data(), packedData.size(), &config, &decoder)))
            {
                Log<LogType::Critical>("Failed to init miniaudio decoder from packed memory: " + filepathOrId);
                return;
            }
        }
        else
        {
            if (!std::filesystem::exists(fsPath)) return;

#ifdef _WIN32
            auto maResult = ma_decoder_init_file_w(fsPath.c_str(), &config, &decoder);
#else
            auto maResult = ma_decoder_init_file(fsPath.c_str(), &config, &decoder);
#endif

            if (!MA_OK(maResult))
            {
                Log<LogType::Warn>("Failed to load loose audio file: " + filepathOrId);
                return;
            }
        }

        const ma_uint64 framesToRead = 1024;
        std::vector<float> chunk(framesToRead * 2);

        while (!shouldBreak())
        {
            ma_uint64 framesRead = 0;
            ma_decoder_read_pcm_frames(&decoder, chunk.data(), framesToRead, &framesRead);

            if (framesRead == 0) break;

            _impl->ApplyFadeIn(chunk.data(), framesRead);

            WriteToRingBuffer(reinterpret_cast<const std::byte*>(chunk.data()), framesRead * BYTES_PER_FRAME, shouldBreak);
        }

        ma_decoder_uninit(&decoder);
    }

    void AudioPlaybackEngine::SetVolume(float volume) const
    {
        if (!IsInitialized()) return;

        ma_sound_set_volume(&_impl->_maSound, volume);
    }

    float AudioPlaybackEngine::GetBufferedAudioDuration() const
    {
        if (!IsInitialized()) return 0.f;

        size_t bytesAvailable = ma_rb_available_read(&_impl->_maDataSource.ringBuffer);
        size_t bytesPerSecond = TARGET_SAMPLE_RATE * TARGET_CHANNELS * sizeof(float);

        return static_cast<float>(bytesAvailable) / static_cast<float>(bytesPerSecond);
    }

    void AudioPlaybackEngine::PrepareForNewAudio()
    {
        if (!IsInitialized()) return;

        if (_impl->_converterInitialized)
        {
            ma_data_converter_uninit(&_impl->_converter, nullptr);
            _impl->_converterInitialized = false;
        }

        _impl->_lastSampleRate = 0;
        _impl->_lastChannels = 0;

        if (_impl->_filtersInitialized)
        {
            ma_hpf_uninit(&_impl->_hpf, nullptr);
            ma_lpf_uninit(&_impl->_lpf, nullptr);
            ma_peak2_uninit(&_impl->_peak, nullptr);

            ma_hpf_config hpfConfig = ma_hpf_config_init(ma_format_f32, TARGET_CHANNELS, TARGET_SAMPLE_RATE, 85.0, 4);
            ma_lpf_config lpfConfig = ma_lpf_config_init(ma_format_f32, TARGET_CHANNELS, TARGET_SAMPLE_RATE, 13000.0, 4);
            ma_peak2_config peakConfig = ma_peak2_config_init(ma_format_f32, TARGET_CHANNELS, TARGET_SAMPLE_RATE, 2.5, 1.2, 3500.0);

            ma_hpf_init(&hpfConfig, nullptr, &_impl->_hpf);
            ma_lpf_init(&lpfConfig, nullptr, &_impl->_lpf);
            ma_peak2_init(&peakConfig, nullptr, &_impl->_peak);
        }

        auto fadeFrames = (TARGET_SAMPLE_RATE / 1000) * 5; // 5ms fadein
        _impl->_totalFadeInFrames = fadeFrames;
        _impl->_fadeInFramesRemaining.store(fadeFrames);
    }

    void AudioPlaybackEngine::ResetRingBuffer()
    {
        if (!IsInitialized()) return;

        auto fadeFrames = (TARGET_SAMPLE_RATE / 1000) * 5; // 5ms fadeout

        _impl->_totalFadeFrames = fadeFrames;
        _impl->_fadeFramesRemaining.store(fadeFrames);
        _impl->_fadeRequested.store(true);
    }

    bool AudioPlaybackEngine::IsPlaying() const
    {
        if (!IsInitialized()) return false;

        return ma_rb_available_read(&_impl->_maDataSource.ringBuffer) > 0;
    }

    bool AudioPlaybackEngine::IsInitialized() const
    {
        return _impl && _impl->_initStage == Impl::InitStage::Complete;
    }
} // VoiceAPI
