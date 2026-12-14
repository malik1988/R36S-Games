// gen_voice.cpp - synthesize the poker call phrases with Windows SAPI TTS
// through the automation (dual) interfaces, which this SDK declares fully.
// Usage: gen_voice.exe <output-dir>
// Writes voice_00.wav .. voice_38.wav (22050 Hz 16-bit mono).
// Build: cl /nologo /EHsc /O2 /utf-8 /Fe:gen_voice.exe gen_voice.cpp sapi.lib ole32.lib

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <sapi.h>
#include <stdio.h>
#include <string>

struct Phrase {
    int id;
    const wchar_t *text;
};

/* IDs must match the VoiceId enum in src/audio.h. */
static const Phrase kPhrases[] = {
    {0, L"\x4e0d\x8981"},                 /* 不要 */
    {1, L"\x4e0d\x53eb"},                 /* 不叫 */
    {2, L"\x4e00\x5206"},                 /* 一分 */
    {3, L"\x4e24\x5206"},                 /* 两分 */
    {4, L"\x4e09\x5206"},                 /* 三分 */
    {5, L"\x53eb\x5730\x4e3b"},           /* 叫地主 */
    {6, L"\x4e00\x4e2a" L"3"},
    {7, L"\x4e00\x4e2a" L"4"},
    {8, L"\x4e00\x4e2a" L"5"},
    {9, L"\x4e00\x4e2a" L"6"},
    {10, L"\x4e00\x4e2a" L"7"},
    {11, L"\x4e00\x4e2a" L"8"},
    {12, L"\x4e00\x4e2a" L"9"},
    {13, L"\x4e00\x4e2a" L"10"},
    {14, L"\x4e00\x4e2a" L"J"},
    {15, L"\x4e00\x4e2a" L"Q"},
    {16, L"\x4e00\x4e2a" L"K"},
    {17, L"\x4e00\x4e2a" L"A"},
    {18, L"\x4e00\x4e2a" L"2"},
    {19, L"\x5c0f\x738b"},                /* 小王 */
    {20, L"\x5927\x738b"},                /* 大王 */
    {21, L"\x5bf9" L"3"},
    {22, L"\x5bf9" L"4"},
    {23, L"\x5bf9" L"5"},
    {24, L"\x5bf9" L"6"},
    {25, L"\x5bf9" L"7"},
    {26, L"\x5bf9" L"8"},
    {27, L"\x5bf9" L"9"},
    {28, L"\x5bf9" L"10"},
    {29, L"\x5bf9" L"J"},
    {30, L"\x5bf9" L"Q"},
    {31, L"\x5bf9" L"K"},
    {32, L"\x5bf9" L"A"},
    {33, L"\x5bf9" L"2"},
    {34, L"\x987a\x5b50"},                /* 顺子 */
    {35, L"\x8fde\x5bf9"},                /* 连对 */
    {36, L"\x98de\x673a"},                /* 飞机 */
    {37, L"\x70b8\x5f39"},                /* 炸弹 */
    {38, L"\x738b\x70b8"},                /* 王炸 */
};

int wmain(int argc, wchar_t **argv)
{
    if (argc < 2) {
        std::wprintf(L"usage: gen_voice.exe <output-dir>\n");
        return 1;
    }
    std::wstring dir = argv[1];

    if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED))) {
        std::wprintf(L"CoInitializeEx failed\n");
        return 1;
    }

    ISpeechVoice *voice = NULL;
    HRESULT hr = CoCreateInstance(CLSID_SpVoice, NULL, CLSCTX_ALL,
                                  __uuidof(ISpeechVoice), (void **)&voice);
    if (FAILED(hr) || !voice) {
        std::wprintf(L"CoCreateInstance(SpVoice) failed: 0x%08lx\n", (unsigned long)hr);
        CoUninitialize();
        return 1;
    }

    /* Prefer a Chinese voice (Language=804, zh-CN). */
    ISpeechObjectTokens *tokens = NULL;
    hr = voice->GetVoices(SysAllocString(L"Language=804"), NULL, &tokens);
    if (SUCCEEDED(hr) && tokens) {
        long count = 0;
        tokens->get_Count(&count);
        std::wprintf(L"zh voices: %ld\n", count);
        if (count > 0) {
            ISpeechObjectToken *token = NULL;
            if (SUCCEEDED(tokens->Item(0, &token)) && token) {
                voice->putref_Voice(token);
                token->Release();
            }
        }
        tokens->Release();
    } else {
        std::wprintf(L"GetVoices(zh) failed: 0x%08lx, using default voice\n",
                     (unsigned long)hr);
    }
    voice->put_Rate(1);
    voice->put_Volume(100);

    int ok = 0;
    for (const Phrase &p : kPhrases) {
        wchar_t path[512];
        swprintf(path, 512, L"%s\\voice_%02d.wav", dir.c_str(), p.id);

        ISpeechFileStream *fs = NULL;
        hr = CoCreateInstance(CLSID_SpFileStream, NULL, CLSCTX_ALL,
                              __uuidof(ISpeechFileStream), (void **)&fs);
        if (FAILED(hr) || !fs) {
            std::wprintf(L"SpFileStream failed: 0x%08lx\n", (unsigned long)hr);
            continue;
        }
        ISpeechAudioFormat *af = NULL;
        if (SUCCEEDED(fs->get_Format(&af)) && af) {
            af->put_Type(SAFT22kHz16BitMono);
            af->Release();
        }
        BSTR bstrPath = SysAllocStringLen(path, (unsigned)wcslen(path));
        hr = fs->Open(bstrPath, SSFMCreateForWrite, FALSE);
        SysFreeString(bstrPath);
        if (FAILED(hr)) {
            std::wprintf(L"open %s failed: 0x%08lx\n", path, (unsigned long)hr);
            fs->Release();
            continue;
        }
        voice->putref_AudioOutputStream(fs);
        BSTR bstrText = SysAllocStringLen(p.text, (unsigned)wcslen(p.text));
        long streamNumber = 0;
        hr = voice->Speak(bstrText, (SpeechVoiceSpeakFlags)0, &streamNumber);
        SysFreeString(bstrText);
        voice->putref_AudioOutputStream(NULL);
        fs->Close();
        fs->Release();
        if (SUCCEEDED(hr)) {
            ++ok;
        } else {
            std::wprintf(L"speak %d failed: 0x%08lx\n", p.id, (unsigned long)hr);
        }
    }

    voice->Release();
    CoUninitialize();
    std::wprintf(L"generated %d/%d\n", ok, (int)(sizeof(kPhrases) / sizeof(kPhrases[0])));
    return ok == (int)(sizeof(kPhrases) / sizeof(kPhrases[0])) ? 0 : 1;
}
