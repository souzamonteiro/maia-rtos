#pragma once
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

// Play guest beep requests asynchronously. Limit input size and queue depth
// so repeated UI events cannot indefinitely postpone the next alarm.
class Audio {
    static constexpr int rate = 44100;
    SDL_AudioDeviceID device = 0;
    bool attempted = false;
    unsigned submitted = 0;

public:
    unsigned count() const { return submitted; }

    void close() {
        if (device) SDL_CloseAudioDevice(device);
        device = 0;
    }

    void beep(int hz, int ms) {
        if (ms <= 0 || ms > 2000 || hz <= 0 || hz >= rate/2) return;
        if (!attempted) {
            attempted = true;
            SDL_AudioSpec spec{};
            spec.freq = rate;
            spec.format = AUDIO_S16SYS;
            spec.channels = 1;
            spec.samples = 512;
            if (SDL_InitSubSystem(SDL_INIT_AUDIO)==0)
                device = SDL_OpenAudioDevice(nullptr,0,&spec,nullptr,0);
            if (device) SDL_PauseAudioDevice(device,0);
            else std::cerr << "Audio unavailable: " << SDL_GetError() << '\n';
        }
        if (!device || SDL_GetQueuedAudioSize(device) > 2*rate*sizeof(Sint16)) return;
        int n = ms*rate/1000;
        std::vector<Sint16> samples(n);
        for (int i=0; i<n; ++i) {
            double envelope = std::min({i,n-1-i,128})/128.0;
            samples[i] = Sint16(5000 * envelope * std::sin(6.283185307179586 * hz * i / rate));
        }
        if (SDL_QueueAudio(device,samples.data(),n*sizeof(Sint16)) != 0)
            throw std::runtime_error(SDL_GetError());
        ++submitted;
    }
};
