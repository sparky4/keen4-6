/*
 * Commander Keen 4-6 Linux Port
 * Sound Manager - replaces ID_SD.C
 *
 * Uses SDL2 audio for PC speaker emulation and basic AdLib synthesis.
 *
 * Original: Copyright (C) 2021 K1n9_Duk3
 * Linux port under GPL v2.
 */

#include "id_heads_linux.h"

/* ===== Global variables ===== */
boolean    AdLibPresent;
boolean    NeedsMusic;
boolean    QuietFX;
SDMode     SoundMode;
SMMode     MusicMode;
longword   TimeCount;

/* ===== Local variables ===== */
static boolean SD_Started;
static void (*SoundUserHook)(void);
static word SoundNumber;
static word DigiNumber;
static Uint32 lasttick;

/* SDL audio */
static SDL_AudioDeviceID audio_dev;
static int audio_rate = 44100;

/* Timer callback for TimeCount (70Hz tick) */
static Uint32 TimerCallback(Uint32 interval, void *param) {
    (void)param;
    TimeCount++;
    if (SoundUserHook)
        SoundUserHook();
    return interval;
}

/* Simple audio callback - generates silence or basic PC speaker tone */
static int pc_speaker_freq = 0;
static int pc_speaker_phase = 0;

static void AudioCallback(void *userdata, Uint8 *stream, int len) {
    int16_t *buf = (int16_t *)stream;
    int samples = len / 2;
    int i;
    (void)userdata;

    if (pc_speaker_freq > 0) {
        int period = audio_rate / pc_speaker_freq;
        if (period < 1) period = 1;
        for (i = 0; i < samples; i++) {
            buf[i] = (pc_speaker_phase < period / 2) ? 4000 : -4000;
            pc_speaker_phase = (pc_speaker_phase + 1) % period;
        }
    } else {
        memset(stream, 0, len);
    }
}

void SD_Startup(void) {
    SDL_AudioSpec want, have;

    if (SD_Started)
        return;

    TimeCount = 0;
    lasttick = SDL_GetTicks();

    /* Set up audio output */
    memset(&want, 0, sizeof(want));
    want.freq = audio_rate;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 512;
    want.callback = AudioCallback;

    audio_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (audio_dev) {
        audio_rate = have.freq;
        SDL_PauseAudioDevice(audio_dev, 0);
    }

    /* Start the 70Hz timer */
    SDL_AddTimer(1000 / 70, TimerCallback, NULL);

    AdLibPresent = true;
    SoundMode = sdm_Off;
    MusicMode = smm_Off;

    SD_Started = true;
}

void SD_Shutdown(void) {
    if (!SD_Started)
        return;

    if (audio_dev) {
        SDL_CloseAudioDevice(audio_dev);
        audio_dev = 0;
    }

    SD_Started = false;
}

void SD_Default(boolean gotit, SDMode sd, SMMode sm) {
    SoundMode = sd;
    MusicMode = sm;
    (void)gotit;
}

boolean SD_SetSoundMode(SDMode mode) {
    SoundMode = mode;
    return true;
}

boolean SD_SetMusicMode(SMMode mode) {
    MusicMode = mode;
    return true;
}

void SD_PlaySound(soundnames sound) {
    SoundNumber = sound;
    /* In a full implementation, this would look up the sound data
       from audiosegs[] and play it through SDL audio */
}

void SD_StopSound(void) {
    SoundNumber = 0;
    pc_speaker_freq = 0;
}

void SD_WaitSoundDone(void) {
    /* Wait until current sound finishes */
}

word SD_SoundPlaying(void) {
    return SoundNumber;
}

void SD_StartMusic(MusicGroup *music) {
    (void)music;
    /* In a full implementation, this would parse the AdLib music data
       and play it through an OPL emulator */
}

void SD_MusicOn(void) {
}

void SD_MusicOff(void) {
}

void SD_FadeOutMusic(void) {
    MusicMode = smm_Off;
}

boolean SD_MusicPlaying(void) {
    return false;
}

void SD_SetUserHook(void (*hook)(void)) {
    SoundUserHook = hook;
}
