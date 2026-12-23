/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * Sound effects through SDL3 audio: SdlSound (see sound.h).
 *
 * Same model as the original DirectSound code (v2-legacy tag): channel 0 is
 * reserved for background music (only when client().settings.domusic is set, which the
 * original never did), channels 1..9 play effects; a new effect takes the
 * first free channel or is dropped. Each channel is an SDL audio stream
 * bound to one playback device, which SDL mixes.
 *
 * Volume and pan keep their DirectSound meaning:
 *   vol: attenuation in hundredths of a dB (0 = full)  -> gain 10^(vol/2000)
 *   pan: -10000..10000, the far side attenuated by |pan| hundredths of a dB
 *
 * WAVs are decoded once (SDL_LoadWAV, converted to stereo float) and kept.
 * The original streamed raw bytes after the header as 8-bit stereo 22050 Hz,
 * which is what every effect file is.
 */
#include "core/compat.h"
#include <stdio.h>
#include <SDL3/SDL.h>
#include "platform/platform.h"
#include "platform/sound.h"
#include "core/common.h"
#include "core/client.h"
#include "app/client_root.h"

#define NCHAN  10
#define NCACHE 64

namespace {

class SdlSound final : public Sound {
  public:
    int init(void) override;
    int play(const char *file, int vol, int pan) override;

  private:
    SDL_AudioDeviceID dev = 0;
    SDL_AudioSpec dev_spec = {}; /* what the channels are converted to */
    SDL_AudioStream *chan[NCHAN] = {};

    struct {
        char name[64];
        float *data; /* interleaved stereo */
        int frames;
    } cache[NCACHE] = {};

    int ncache = 0;
    int song = 0; /* the next of the three songs */

    int load(const char *file);
    void queue(int c, int s, int vol, int pan);
    void music_more(void);
    static void SDLCALL music_callback(void *self, SDL_AudioStream *stream, int additional, int total);
};

/* cache index of the decoded sound, -1 if it can't be read */
int SdlSound::load(const char *file)
{
    SDL_AudioSpec spec, dst;
    Uint8 *raw = NULL, *conv = NULL;
    Uint32 rawlen;
    int n, convlen;

    for (n = 0; n < ncache; n++) {
        if (!strcmp(cache[n].name, file)) {
            return cache[n].data ? n : -1;
        }
    }
    if (ncache == NCACHE || strlen(file) >= sizeof(cache[0].name)) {
        return -1;
    }

    n = ncache++;
    snprintf(cache[n].name, sizeof(cache[n].name), "%s", file);
    cache[n].data = NULL;
    cache[n].frames = 0;

    if (!SDL_LoadWAV(file, &spec, &raw, &rawlen)) {
        xlog(0, "%s: %s", file, SDL_GetError());
        return -1;
    }
    dst.format = SDL_AUDIO_F32;
    dst.channels = 2;
    dst.freq = dev_spec.freq;
    if (!SDL_ConvertAudioSamples(&spec, raw, (int)rawlen, &dst, &conv, &convlen)) {
        xlog(0, "%s: %s", file, SDL_GetError());
        SDL_free(raw);
        return -1;
    }
    SDL_free(raw);
    cache[n].data = (float *)conv;
    cache[n].frames = convlen / (int)(2 * sizeof(float));
    return n;
}

/* queue sound s on channel c with DirectSound volume and pan */
void SdlSound::queue(int c, int s, int vol, int pan)
{
    float gain, gl, gr, *buf;
    int i, frames = cache[s].frames;

    if (vol > 0) {
        vol = 0;
    }
    if (vol < -10000) {
        vol = -10000;
    }
    if (pan < -10000) {
        pan = -10000;
    }
    if (pan > 10000) {
        pan = 10000;
    }
    gain = SDL_powf(10.0f, vol / 2000.0f);
    gl = gain * (pan > 0 ? SDL_powf(10.0f, -pan / 2000.0f) : 1.0f);
    gr = gain * (pan < 0 ? SDL_powf(10.0f, pan / 2000.0f) : 1.0f);

    buf = (float *)SDL_malloc((size_t)frames * 2 * sizeof(float));
    if (!buf) {
        return;
    }
    for (i = 0; i < frames; i++) {
        buf[i * 2] = cache[s].data[i * 2] * gl;
        buf[i * 2 + 1] = cache[s].data[i * 2 + 1] * gr;
    }
    SDL_ClearAudioStream(chan[c]);
    SDL_PutAudioStreamData(chan[c], buf, frames * 2 * (int)sizeof(float));
    SDL_FlushAudioStream(chan[c]);
    SDL_free(buf);
}

/* channel 0: the three songs in turn, as the original sounder() did */
void SdlSound::music_more(void)
{
    static const char *const songs[3] = {"sfx/s2.wav", "sfx/intro.wav", "sfx/mission.wav"};
    int s;

    if (!client().settings.domusic || SDL_GetAudioStreamQueued(chan[0]) > 0) {
        return;
    }
    s = load(songs[song]);
    song = (song + 1) % 3;
    if (s >= 0) {
        queue(0, s, -300, 0);
    }
}

void SDLCALL SdlSound::music_callback(void *self, SDL_AudioStream *stream, int additional, int total)
{
    (void)stream;
    (void)additional;
    (void)total;
    static_cast<SdlSound *>(self)->music_more();
}

int SdlSound::init(void)
{
    SDL_AudioSpec spec;
    int n;

    if (!client().settings.dosound && !client().settings.domusic) {
        return -1;
    }

    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        client().settings.dosound = client().settings.domusic = 0;
        return -1;
    }

    /* the original's primary buffer format */
    spec.format = SDL_AUDIO_F32;
    spec.channels = 2;
    spec.freq = 22050;
    dev = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec);
    if (!dev) {
        client().settings.dosound = client().settings.domusic = 0;
        return -1;
    }
    dev_spec = spec;

    for (n = 0; n < NCHAN; n++) {
        chan[n] = SDL_CreateAudioStream(&dev_spec, NULL);
        if (!chan[n] || !SDL_BindAudioStream(dev, chan[n])) {
            client().settings.dosound = client().settings.domusic = 0;
            return -1;
        }
    }
    SDL_SetAudioStreamGetCallback(chan[0], music_callback, this);
    return 0;
}

int SdlSound::play(const char *file, int vol, int pan)
{
    int n, s;

    if (!client().settings.dosound || !dev) {
        return 0;
    }

    for (n = 1; n < NCHAN; n++) {
        if (SDL_GetAudioStreamQueued(chan[n]) == 0) {
            break;
        }
    }
    if (n == NCHAN) {
        return -1; /* not enough channels, as before */
    }

    s = load(file);
    if (s < 0) {
        return n; /* the original also gave the slot and logged the error */
    }
    queue(n, s, vol, pan);
    return n;
}

} // namespace

std::unique_ptr<Sound> make_sdl_sound(void)
{
    return std::make_unique<SdlSound>();
}
