#include "SAPISpeechEngine.h"
#include <Helpers.h>

namespace VoiceAPI
{
    class SAPICustomStream : public ISpStreamFormat
    {
    public:
        virtual ~SAPICustomStream() = default;

        SAPICustomStream(ProgressCallback cb) : _refCount(1), _callback(std::move(cb))
        {
            _format.AssignFormat(SPSF_24kHz16BitMono);
        }

        // --- IUnknown ---
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override
        {
            if (riid == IID_IUnknown || riid == IID_IStream || riid == IID_ISequentialStream || riid == IID_ISpStreamFormat)
            {
                *ppv = static_cast<ISpStreamFormat*>(this);
                AddRef();
                return S_OK;
            }
            *ppv = nullptr;
            return E_NOINTERFACE;
        }

        ULONG STDMETHODCALLTYPE AddRef() override { return ++_refCount; }

        ULONG STDMETHODCALLTYPE Release() override
        {
            ULONG ref = --_refCount;
            if (ref == 0) delete this;
            return ref;
        }

        HRESULT STDMETHODCALLTYPE Read(void* pv, ULONG cb, ULONG* pcbRead) override { return E_NOTIMPL; }

        HRESULT STDMETHODCALLTYPE Write(const void* pv, ULONG cb, ULONG* pcbWritten) override
        {
            if (cb > 0 && _callback)
            {
                const int16_t* pcm16 = static_cast<const int16_t*>(pv);
                size_t samples = cb / sizeof(int16_t);

                AudioData data;
                data.sampleRate = 24000;
                data.channels = 1;
                data.pcmData.reserve(samples);

                for (size_t i = 0; i < samples; ++i)
                {
                    data.pcmData.push_back(pcm16[i] / 32768.0f);
                }

                if (_callback(std::move(data)) == 0)
                {
                    if (pcbWritten) *pcbWritten = 0;
                    return E_ABORT;
                }
            }
            if (pcbWritten) *pcbWritten = cb;
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE Seek(LARGE_INTEGER dlibMove, DWORD dwOrigin, ULARGE_INTEGER* plibNewPosition) override
        {
            if (plibNewPosition) plibNewPosition->QuadPart = 0;
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE SetSize(ULARGE_INTEGER libNewSize) override { return S_OK; }
        HRESULT STDMETHODCALLTYPE CopyTo(IStream* pstm, ULARGE_INTEGER cb, ULARGE_INTEGER* pcbRead, ULARGE_INTEGER* pcbWritten) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Commit(DWORD grfCommitFlags) override { return S_OK; }
        HRESULT STDMETHODCALLTYPE Revert() override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE LockRegion(ULARGE_INTEGER libOffset, ULARGE_INTEGER cb, DWORD dwLockType) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE UnlockRegion(ULARGE_INTEGER libOffset, ULARGE_INTEGER cb, DWORD dwLockType) override { return E_NOTIMPL; }

        HRESULT STDMETHODCALLTYPE Stat(STATSTG* pstatstg, DWORD grfStatFlag) override
        {
            memset(pstatstg, 0, sizeof(STATSTG));
            pstatstg->type = STGTY_STREAM;
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE Clone(IStream** ppstm) override { return E_NOTIMPL; }

        HRESULT STDMETHODCALLTYPE GetFormat(GUID* pFormatId, WAVEFORMATEX** ppCoMemWaveFormatEx) override
        {
            if (pFormatId) *pFormatId = _format.FormatId();
            if (ppCoMemWaveFormatEx)
            {
                const WAVEFORMATEX* pWav = _format.WaveFormatExPtr();
                if (pWav)
                {
                    ULONG size = sizeof(WAVEFORMATEX) + pWav->cbSize;
                    *ppCoMemWaveFormatEx = static_cast<WAVEFORMATEX*>(CoTaskMemAlloc(size));
                    if (*ppCoMemWaveFormatEx) memcpy(*ppCoMemWaveFormatEx, pWav, size);
                    else return E_OUTOFMEMORY;
                }
                else
                {
                    *ppCoMemWaveFormatEx = nullptr;
                }
            }
            return S_OK;
        }

    private:
        std::atomic<ULONG> _refCount;
        ProgressCallback _callback;
        CSpStreamFormat _format;
    };

    void SAPISpeechEngine::EnsureInitialized()
    {
        if (_voice) return;

        HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);

        if (hr == S_OK || hr == S_FALSE)
        {
            _ownsCom = true;
        }
        else if (hr != RPC_E_CHANGED_MODE && FAILED(hr))
        {
            throw std::runtime_error("CoInitializeEx failed");
        }

        if (FAILED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice, reinterpret_cast<void**>(&_voice))))
        {
            throw std::runtime_error("CoCreateInstance failed");
        }
    }


    SAPISpeechEngine::SAPISpeechEngine(std::string_view rootFilepath,
                                       std::string_view model,
                                       EngineOptions options,
                                       const ModelMetadataManager& metaData) : ISpeechEngine(rootFilepath, model, options, metaData)
    {
        if (IsRunningInProton()) throw std::runtime_error("Trying to use SAPI enabled DLL in proton");

        for (const auto& [key, value] : options)
        {
            SAPISpeechEngine::SetOption(key, value);
        }
    }

    AudioData SAPISpeechEngine::Synthesize(SpeechSegment segment, ProgressCallback progressCallback)
    {
        EnsureInitialized();

        if (!_voice || !ValidateSegment(segment)) return {};

        _abortRequested = false;

        CComPtr<SAPICustomStream> customStream;
        customStream.Attach(new SAPICustomStream(progressCallback));

        if (FAILED(_voice->SetOutput(customStream, true)))
        {
            return {};
        }

        auto wtext = Utf8ToWide(ConvertToMSXml(segment));

        auto speakHr = _voice->Speak(wtext.c_str(), SPF_IS_XML | SPF_ASYNC, nullptr);

        // Because returning E_ABORT inside SAPICustomStream::Write only skips current speech
        // chunk we have to make speech async to interrupt the entire Synthesizing process
        while (speakHr == S_OK)
        {
            auto hr = _voice->WaitUntilDone(2);

            if (hr == S_OK)
            {
                break;
            }
            if (FAILED(hr))
            {
                Log<LogType::Error>("SAPI WaitUntilDone failed critically with HRESULT: ", std::to_string(hr));
                break;
            }


            if (_abortRequested.load())
            {
                Log("Abort requested! Purging SAPI queue...");
                _voice->Speak(nullptr, SPF_PURGEBEFORESPEAK | SPF_ASYNC, nullptr);
                break;
            }
        }

        return {};
    }

    void SAPISpeechEngine::SetOption(std::string_view key, std::string_view value)
    {
    }

    std::vector<VoiceData> SAPISpeechEngine::GetVoices(bool evaluate)
    {
        static std::vector<VoiceData> voiceList;

        auto populateMap = [this]()
        {
            for (const auto& voice : voiceList)
            {
                _voiceIdToEngineId[voice.ID()] = voice.name;
            }
        };

        if (!evaluate && !voiceList.empty())
        {
            populateMap();
            return voiceList;
        }

        try
        {
            EnsureInitialized();
        }
        catch (...)
        {
            populateMap();
            return voiceList;
        }

        CComPtr<ISpObjectTokenCategory> cpSpCategory;
        if (FAILED(SpGetCategoryFromId(SPCAT_VOICES, &cpSpCategory)))
        {
            populateMap();
            return voiceList;
        }

        CComPtr<IEnumSpObjectTokens> cpSpEnumTokens;
        if (FAILED(cpSpCategory->EnumTokens(nullptr, nullptr, &cpSpEnumTokens)))
        {
            populateMap();
            return voiceList;
        }

        ULONG vCount = 0;
        if (FAILED(cpSpEnumTokens->GetCount(&vCount)))
        {
            populateMap();
            return voiceList;
        }

        voiceList.clear();

        for (ULONG i = 0; i < vCount; ++i)
        {
            CComPtr<ISpObjectToken> pSpTok;
            if (cpSpEnumTokens->Next(1, &pSpTok, nullptr) != S_OK)
            {
                break;
            }

            CComPtr<ISpDataKey> pAttribs;
            HRESULT hrKey = pSpTok->OpenKey(SPTOKENKEY_ATTRIBUTES, &pAttribs);

            CSpDynamicString voiceName;
            HRESULT hrName = E_FAIL;

            if (SUCCEEDED(hrKey))
            {
                hrName = pAttribs->GetStringValue(L"Name", &voiceName);
            }

            if (FAILED(hrName))
            {
                SpGetDescription(pSpTok, &voiceName);
            }

            LANGID langid;
            if (FAILED(SpGetLanguageFromVoiceToken(pSpTok, &langid)))
            {
                continue;
            }

            int size = GetLocaleInfoW(langid, LOCALE_SENGLISHDISPLAYNAME, nullptr, 0);
            if (size > 0)
            {
                std::wstring localeName(size - 1, L'\0');
                GetLocaleInfoW(langid, LOCALE_SENGLISHDISPLAYNAME, &localeName[0], size);

                if (pAttribs)
                {
                    CSpDynamicString naturalVoiceType;
                    if (SUCCEEDED(pAttribs->GetStringValue(L"NaturalVoiceType", &naturalVoiceType)))
                    {
                        size_t pos = localeName.find(L'(');
                        if (pos != std::wstring::npos)
                            localeName.insert(pos, L"Natural ");
                        else
                            localeName.append(L" Natural");
                    }
                }

                std::wstring wVoiceName = voiceName ? voiceName.m_psz : L"Unknown";

                VoiceData data;
                data.engineID = static_cast<int>(i);
                data.name = WideToUtf8(wVoiceName);
                data.nationality = WideToUtf8(localeName);

                voiceList.push_back(data);
            }
        }

        populateMap();
        return voiceList;
    }

    std::vector<std::string> SAPISpeechEngine::GetSupportedFeatures() const
    {
        return {
            "volume",
            "speed",
            "pitch"
        };
    }

    SAPISpeechEngine::~SAPISpeechEngine() noexcept
    {
        if (_voice)
        {
            _voice->Release();
            _voice = nullptr;
        }
        if (_ownsCom)
        {
            CoUninitialize();
        }
    }

    std::string SAPISpeechEngine::ConvertToMSXml(const SpeechSegment& segment)
    {
        std::stringstream xml;

        xml << R"(<speak version="1.0" xmlns="http://www.w3.org/2001/10/synthesis" xmlns:mstts="http://www.w3.org/2001/mstts">)";

        if (auto voiceId = _voiceIdToEngineId.find(segment.speaker); voiceId != _voiceIdToEngineId.end())
        {
            xml << "<voice required=\"Name=" << voiceId->second << "\">";
        }
        else
        {
            xml << "<voice required=\"Gender=Male\">";
        }

        // [-10, +10]
        int sapiRate = 0;
        if (segment.speed > 1.0f)
        {
            sapiRate = static_cast<int>((segment.speed - 1.0f) * 10.0f);
        }
        else if (segment.speed < 1.0f)
        {
            sapiRate = static_cast<int>((segment.speed - 1.0f) * 10.0f);
        }

        // [-10, +10]
        int sapiPitch = segment.pitch;

        xml << "<pitch absmiddle=\"" << sapiPitch << "\">";
        xml << "<rate absspeed=\"" << sapiRate << "\">";

        xml << segment.text;

        xml << "</rate>";
        xml << "</pitch>";

        xml << "</voice>";
        xml << "</speak>";

        return xml.str();
    }

    std::vector<std::string> SAPISpeechEngine::GetModels() const
    {
        return {};
    }

    std::string SAPISpeechEngine::GetCurrentModel() const
    {
        return "None";
    }

    EngineType SAPISpeechEngine::GetEngineType() const
    {
        return EngineType::SAPI;
    }

    bool SAPISpeechEngine::SwitchModel(std::string_view newModel)
    {
        return true;
    }

    void SAPISpeechEngine::Abort()
    {
        _abortRequested = true;
    }
} // VoiceAPI
