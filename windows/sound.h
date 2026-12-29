#pragma once
// Windows adaptation of sound/eq/eq.blood and sound/eq/presets.blood.
const W presets[] = {L"Без изменений", L"Больше баса", L"Меньше баса", L"Вокал",    L"Высокие", L"Громкость",
                     L"Рок",           L"Электроника", L"Акустика",    L"Классика", L"Подкаст", L"Ночь"};
const float curves[][11] = {{},
                            {-3, 5, 5, 4, 2.5, .5},
                            {0, -6, -5, -4, -2, -.5},
                            {-2, -3, -3, -2, 0, 2, 3.5, 4, 3, 1},
                            {-3, 0, 0, 0, 0, 0, .5, 2, 3.5, 5, 5},
                            {-3, 5, 4, 2, 0, -1, -1, 0, 2, 4, 5},
                            {-2.5, 4, 3.5, 2, 0, -1, -.5, 1, 2.5, 3.5, 3.5},
                            {-2.5, 4.5, 4, 1.5, 0, -1.5, 1, .5, 1.5, 3.5, 4},
                            {-2, 2.5, 2.5, 2, .5, 1, 1, 2, 2.5, 2, 1},
                            {-1.5, 2.5, 2, 1.5, 1, -.5, -.5, 0, 1.5, 2, 2.5},
                            {-2, -8, -5, -1, 0, 1, 3, 4, 2.5, 0, -2},
                            {-3, -8, -6, -3, 0, 1, 1.5, 1.5, 0, -2, -3}};
atomic<float> gains[11]{}, level[64]{};
atomic<int> volume = 65;
int preset = 0;
void setPreset(int n) {
    preset = n;
    for (int i = 0; i < 11; i++)
        gains[i] = curves[n][i];
}
struct Bell {
    double g = 0, a1 = 0, a2 = 0, a3 = 0, m = 0, z1[2]{}, z2[2]{}, db = 0;
    void tune(double target) {
        if (db == target)
            return;
        db += .15 * (target - db);
        if (abs(db - target) < .0001)
            db = target;
        if (db == 0) {
            z1[0] = z1[1] = z2[0] = z2[1] = 0;
            return;
        }
        double a = pow(10., db / 40), k = 1 / (sqrt(2.) * a);
        a1 = 1 / (1 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
        m = k * (a * a - 1);
    }
    double pass(double x, int c) {
        double v3 = x - z2[c], v1 = a1 * z1[c] + a2 * v3, v2 = z2[c] + a2 * z1[c] + a3 * v3;
        z1[c] = 2 * v1 - z1[c];
        z2[c] = 2 * v2 - z2[c];
        return x + m * v1;
    }
};
struct Eq {
    Bell b[10];
    double peak = 0, gain = 1, pre = 1;
    int hold = 0;
    Eq() {
        for (int i = 0; i < 10; i++)
            b[i].g = tan(3.141592653589793 * 31.25 * (1 << i) / 44100);
    }
    static double soft(double x) {
        return abs(x) <= .95 ? x : copysign(.95 + .05 * tanh((abs(x) - .95) * 20), x);
    }
    void run(short *p, int frames) {
        double vol = volume.load() / 100.;
        vol *= vol;
        bool flat = true;
        for (int i = 0; i < 10; i++)
            if (gains[i + 1] != 0 || b[i].db != 0)
                flat = false;
        for (int i = 0; i < frames; i++) {
            if (i % 32 == 0 && !flat)
                for (int n = 0; n < 10; n++)
                    b[n].tune(gains[n + 1]);
            if (i % 32 == 0)
                pre += .15 * (pow(10., gains[0] / 20.) - pre);
            double l = p[2 * i] / 32768. * pre, r = p[2 * i + 1] / 32768. * pre;
            if (!flat)
                for (auto &f : b)
                    if (f.db != 0) {
                        l = f.pass(l, 0);
                        r = f.pass(r, 1);
                    }
            if (!flat || abs(pre - 1) > .0001) {
                double hi = max(abs(l), abs(r));
                if (hi >= peak * .99) {
                    peak = max(peak, hi);
                    hold = 1100;
                } else if (hold)
                    hold--;
                else
                    peak *= .99984885;
                gain += ((peak > .95 ? .95 / peak : 1.) - gain) * .0224;
                l = soft(l * gain);
                r = soft(r * gain);
            }
            if (i % max(1, frames / 64) == 0)
                level[min(63, i * 64 / frames)] = (float)((l + r) * .5);
            p[2 * i] = short(clamp(l * vol, -1., 1.) * 32767);
            p[2 * i + 1] = short(clamp(r * vol, -1., 1.) * 32767);
        }
    }
};
struct Device {
    struct Block {
        WAVEHDR head{};
        vector<short> data;
    };
    HWAVEOUT out = nullptr;
    HANDLE signal = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    Block slots[5];
    int cursor = 0;
    void open() {
        WAVEFORMATEX fmt = {WAVE_FORMAT_PCM, 2, 44100, 176400, 4, 16, 0};
        if (waveOutOpen(&out, WAVE_MAPPER, &fmt, (DWORD_PTR)signal, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR)
            throw W(L"Нет доступного аудиовыхода Windows");
    }
    ~Device() {
        if (out) {
            waveOutReset(out);
            for (auto &b : slots)
                waveOutUnprepareHeader(out, &b.head, sizeof(WAVEHDR));
            waveOutClose(out);
        }
        CloseHandle(signal);
    }
    bool busy(Block &b) { return (b.head.dwFlags & WHDR_INQUEUE) != 0; }
    void send(short *data, int frames, Eq &eq) {
        Block &b = slots[cursor];
        cursor = (cursor + 1) % 5;
        auto &h = b.head;
        if (h.dwFlags & WHDR_PREPARED)
            waveOutUnprepareHeader(out, &h, sizeof h);
        b.data.assign(data, data + frames * 2);
        eq.run(b.data.data(), frames);
        h = {};
        h.lpData = (LPSTR)b.data.data();
        h.dwBufferLength = frames * 4;
        if (waveOutPrepareHeader(out, &h, sizeof h) || waveOutWrite(out, &h, sizeof h))
            throw W(L"Не удалось передать звук устройству");
    }
};
ComPtr<IMFSourceReader> decoder(W path) {
    static HRESULT started = MFStartup(MF_VERSION);
    check(started);
    ComPtr<IMFSourceReader> rd;
    if (FAILED(MFCreateSourceReaderFromURL(path.c_str(), nullptr, &rd)))
        throw W(L"Проверь файл и установленные аудиокодеки Windows");
    ComPtr<IMFMediaType> fmt;
    check(MFCreateMediaType(&fmt));
    fmt->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    fmt->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
    fmt->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
    fmt->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
    fmt->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, 44100);
    fmt->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4);
    fmt->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 176400);
    check(rd->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS, FALSE));
    check(rd->SetStreamSelection(MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE));
    check(rd->SetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, fmt.Get()));
    return rd;
}
Worker &audioWorker = *new Worker;
atomic<int> generation = 0, positionMs = 0, lengthMs = 0;
atomic<bool> paused = true;
void finished(bool ok);
void playFile(Item t, int start = 0, bool pause = false) {
    int tag = ++generation;
    positionMs = start;
    paused = pause;
    lengthMs = t.ms;
    audioWorker.push([=] {
        try {
            if (tag != generation)
                return;
            auto rd = decoder(t.id);
            if (tag != generation)
                return;
            PROPVARIANT pv{};
            if (SUCCEEDED(rd->GetPresentationAttribute(MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &pv)) &&
                pv.vt == VT_UI8)
                lengthMs = (int)(pv.uhVal.QuadPart / 10000);
            PropVariantClear(&pv);
            if (start) {
                pv.vt = VT_I8;
                pv.hVal.QuadPart = start * 10000LL;
                check(rd->SetCurrentPosition(GUID_NULL, pv));
            }
            Device dev;
            dev.open();
            Eq eq;
            bool frozen = false;
            auto ready = [&](bool drain) {
                while (tag == generation) {
                    if (paused != frozen) {
                        frozen = paused.load();
                        if (frozen)
                            waveOutPause(dev.out);
                        else
                            waveOutRestart(dev.out);
                    }
                    MMTIME now{};
                    now.wType = TIME_SAMPLES;
                    if (!waveOutGetPosition(dev.out, &now, sizeof now) && now.wType == TIME_SAMPLES)
                        positionMs = start + (int)(now.u.sample * 1000ULL / 44100);
                    bool busy = dev.busy(dev.slots[dev.cursor]);
                    if (drain)
                        for (auto &b : dev.slots)
                            busy |= dev.busy(b);
                    if (!busy && !frozen)
                        return true;
                    WaitForSingleObject(dev.signal, frozen ? 40 : 20);
                }
                return false;
            };
            while (tag == generation) {
                DWORD flags = 0;
                ComPtr<IMFSample> sample;
                LONGLONG time;
                check(rd->ReadSample(MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &flags, &time, &sample));
                if (sample) {
                    ComPtr<IMFMediaBuffer> buf;
                    check(sample->ConvertToContiguousBuffer(&buf));
                    BYTE *ptr;
                    DWORD size;
                    check(buf->Lock(&ptr, nullptr, &size));
                    int first = (int)min<LONGLONG>(
                        size / 4, max<LONGLONG>(0, (start * 10000LL - time) * 44100 / 10000000));
                    for (int i = first; i < int(size / 4) && ready(false); i += 1024)
                        dev.send((short *)ptr + 2 * i, min(1024, (int)size / 4 - i), eq);
                    buf->Unlock();
                }
                if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
                    if (ready(true))
                        post([tag] {
                            if (tag == generation)
                                finished(true);
                        });
                    return;
                }
                if (flags & MF_SOURCE_READERF_ERROR)
                    throw W(L"Ошибка декодирования аудио");
            }
        } catch (...) {
            post([tag] {
                if (tag == generation)
                    finished(false);
            });
            throw;
        }
    });
}
