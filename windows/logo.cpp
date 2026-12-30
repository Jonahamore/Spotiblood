#define UNICODE
#define _UNICODE
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlwapi.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mmsystem.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <string>
#include "resources.h"
using Microsoft::WRL::ComPtr;

namespace {
void require(bool ok) {
    if (!ok)
        throw 1;
}
void checked(HRESULT hr) {
    require(SUCCEEDED(hr));
}

// Keep the optional decoder out of normal startup, including on Windows N.
struct Module {
    HMODULE handle;
    explicit Module(const wchar_t *name) : handle(LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) {
        require(handle != nullptr);
    }
    ~Module() { FreeLibrary(handle); }
    template <class F> F resolve(const char *name) {
        auto address = GetProcAddress(handle, name);
        require(address != nullptr);
        return reinterpret_cast<F>(address);
    }
};
struct Runtime {
    Module platform{L"mfplat.dll"}, readwrite{L"mfreadwrite.dll"};
    decltype(&MFShutdown) shutdown = platform.resolve<decltype(&MFShutdown)>("MFShutdown");
    Runtime() { checked(platform.resolve<decltype(&MFStartup)>("MFStartup")(MF_VERSION, MFSTARTUP_FULL)); }
    ~Runtime() { shutdown(); }
};
struct Output {
    struct Block {
        WAVEHDR head{};
        std::array<short, 2048> pcm;
    };
    std::array<Block, 4> blocks{};
    unsigned cursor = 0;
    HWAVEOUT out = nullptr;
    HANDLE ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    void open() {
        WAVEFORMATEX fmt{WAVE_FORMAT_PCM, 2, 44100, 176400, 4, 16, 0};
        require(ready && waveOutOpen(&out, WAVE_MAPPER, &fmt, reinterpret_cast<DWORD_PTR>(ready), 0,
                                     CALLBACK_EVENT) == MMSYSERR_NOERROR);
    }
    void wait(Block &block) {
        auto &h = block.head;
        if (!(h.dwFlags & WHDR_PREPARED))
            return;
        while (h.dwFlags & WHDR_INQUEUE)
            require(WaitForSingleObject(ready, 3000) == WAIT_OBJECT_0);
        require(!waveOutUnprepareHeader(out, &h, sizeof h));
    }
    void send(const short *data, size_t samples, int volume) {
        while (samples) {
            auto &b = blocks[cursor++ % blocks.size()];
            wait(b);
            auto n = std::min(b.pcm.size(), samples);
            for (size_t i = 0; i < n; i++)
                b.pcm[i] = short(int(data[i]) * volume / 100);
            auto &h = b.head;
            h = {};
            h.lpData = reinterpret_cast<LPSTR>(b.pcm.data());
            h.dwBufferLength = DWORD(n * sizeof(short));
            require(!waveOutPrepareHeader(out, &h, sizeof h) && !waveOutWrite(out, &h, sizeof h));
            samples -= n;
            data += n;
        }
    }
    ~Output() {
        if (out) {
            waveOutReset(out);
            for (auto &b : blocks)
                if (b.head.dwFlags & WHDR_PREPARED)
                    waveOutUnprepareHeader(out, &b.head, sizeof b.head);
            waveOutClose(out);
        }
        if (ready)
            CloseHandle(ready);
    }
};
struct Locked {
    IMFMediaBuffer *buffer;
    BYTE *bytes = nullptr;
    DWORD length = 0;
    explicit Locked(IMFMediaBuffer *b) : buffer(b) { checked(buffer->Lock(&bytes, nullptr, &length)); }
    ~Locked() { buffer->Unlock(); }
};
ComPtr<IMFSourceReader> openBuiltInLogoSound(Runtime &mf) {
    HMODULE app = GetModuleHandleW(nullptr);
    HRSRC resource = FindResourceW(app, MAKEINTRESOURCEW(IDR_LOGO_SOUND), RT_RCDATA);
    require(resource != nullptr);
    auto size = SizeofResource(app, resource);
    auto data = static_cast<const BYTE *>(LockResource(LoadResource(app, resource)));
    require(data && size);
    ComPtr<IStream> stream;
    stream.Attach(SHCreateMemStream(data, size));
    require(stream != nullptr);
    ComPtr<IMFByteStream> bytes;
    checked(mf.platform.resolve<decltype(&MFCreateMFByteStreamOnStream)>("MFCreateMFByteStreamOnStream")(
        stream.Get(), &bytes));
    ComPtr<IMFAttributes> properties;
    checked(bytes.As(&properties));
    checked(properties->SetString(MF_BYTESTREAM_CONTENT_TYPE, L"audio/mpeg"));
    checked(properties->SetString(MF_BYTESTREAM_ORIGIN_NAME, L"anime-ahh.mp3"));
    ComPtr<IMFSourceReader> reader;
    checked(mf.readwrite.resolve<decltype(&MFCreateSourceReaderFromByteStream)>(
        "MFCreateSourceReaderFromByteStream")(bytes.Get(), nullptr, &reader));
    return reader;
}
} // namespace

// Audio only. Run on a dedicated MTA thread. Return the actual number of stereo frames sent.
unsigned long long playLogoFile(const std::wstring &path, int volume) noexcept {
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
        return 0;
    unsigned long long frames = 0;
    try {
        Runtime mf;
        ComPtr<IMFSourceReader> reader;
        if (path.empty())
            reader = openBuiltInLogoSound(mf);
        else
            checked(mf.readwrite.resolve<decltype(&MFCreateSourceReaderFromURL)>("MFCreateSourceReaderFromURL")(
                path.c_str(), nullptr, &reader));
        constexpr DWORD audio = MF_SOURCE_READER_FIRST_AUDIO_STREAM;
        checked(reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS, FALSE));
        checked(reader->SetStreamSelection(audio, TRUE));
        ComPtr<IMFMediaType> type;
        checked(mf.platform.resolve<decltype(&MFCreateMediaType)>("MFCreateMediaType")(&type));
        checked(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio));
        checked(type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM));
        checked(type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2));
        checked(type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16));
        checked(type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, 44100));
        checked(type->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4));
        checked(type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 176400));
        checked(reader->SetCurrentMediaType(audio, nullptr, type.Get()));
        Output sink;
        sink.open();
        for (;;) {
            DWORD flags = 0;
            ComPtr<IMFSample> sample;
            checked(reader->ReadSample(audio, 0, nullptr, &flags, nullptr, &sample));
            require(!(flags & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)));
            if (sample) {
                ComPtr<IMFMediaBuffer> buffer;
                checked(sample->ConvertToContiguousBuffer(&buffer));
                Locked data(buffer.Get());
                require(data.length % 4 == 0);
                sink.send(reinterpret_cast<const short *>(data.bytes), data.length / 2, volume);
                frames += data.length / 4;
            }
            if (flags & MF_SOURCE_READERF_ENDOFSTREAM)
                break;
        }
        for (auto &b : sink.blocks)
            sink.wait(b);
    } catch (...) {
        frames = 0;
    }
    CoUninitialize();
    return frames;
}
