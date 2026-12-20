#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat.h"
#include "pd_priv.h"
#include "sounds.h"

typedef struct {
    AudioSample *sample;
    SamplePlayer *player;
    int tried;
} Sfx;

static Sfx sfx[SOUND_COUNT];

static FilePlayer *music_fp;
static SoundSequence *music_seq;
static PDSynthInstrument *seq_inst[16];
static PDSynth *seq_synth[16];
static int seq_tracks;

void pd_audio_init(void)
{
    music_fp = pd->sound->fileplayer->newPlayer();
}

static void seq_clear(void)
{
    if (music_seq) {
        pd->sound->sequence->stop(music_seq);
        pd->sound->sequence->freeSequence(music_seq);
        music_seq = NULL;
    }
    for (int i = 0; i < seq_tracks; i++) {
        pd->sound->instrument->freeInstrument(seq_inst[i]);
        pd->sound->synth->freeSynth(seq_synth[i]);
        seq_inst[i] = NULL;
        seq_synth[i] = NULL;
    }
    seq_tracks = 0;
}

void pd_audio_shutdown(void)
{
    seq_clear();
    if (music_fp) {
        pd->sound->fileplayer->stop(music_fp);
        pd->sound->fileplayer->freePlayer(music_fp);
        music_fp = NULL;
    }
    for (int i = 0; i < SOUND_COUNT; i++) {
        if (sfx[i].player) pd->sound->sampleplayer->freePlayer(sfx[i].player);
        if (sfx[i].sample) pd->sound->sample->freeSample(sfx[i].sample);
    }
}

void plat_sfx_play(int id)
{
    if (id < 0 || id >= SOUND_COUNT) return;
    Sfx *s = &sfx[id];
    if (!s->tried) {
        char path[48];
        s->tried = 1;
        snprintf(path, sizeof path, "snd/%s", sound_names[id]);
        s->sample = pd->sound->sample->load(path);
        s->player = pd->sound->sampleplayer->newPlayer();
        if (s->sample && s->player) pd->sound->sampleplayer->setSample(s->player, s->sample);
        else plat_log("sound %s missing", path);
    }
    if (!s->sample || !s->player) return;
    pd->sound->sampleplayer->stop(s->player);
    pd->sound->sampleplayer->play(s->player, 1, 1.0f);
}

void plat_music_stop(void)
{
    if (music_fp) pd->sound->fileplayer->stop(music_fp);
    seq_clear();
}

static int file_exists(const char *path)
{
    FileStat st;
    return pd->file->stat(path, &st) == 0;
}

// MIDI fallback: one plain synth voice per track, tracks alternate waveforms
static int play_midi(const char *path, int loop)
{
    static const SoundWaveform waves[] = { kWaveformSquare, kWaveformTriangle, kWaveformSawtooth, kWaveformSine };
    const struct playdate_sound_sequence *sq = pd->sound->sequence;
    music_seq = sq->newSequence();
    if (!music_seq || !sq->loadMIDIFile(music_seq, path)) {
        seq_clear();
        return 0;
    }
    int n = sq->getTrackCount(music_seq);
    for (int i = 0; i < n && i < 16; i++) {
        SequenceTrack *tr = sq->getTrackAtIndex(music_seq, (unsigned)i);
        if (!tr) continue;
        PDSynth *sy = pd->sound->synth->newSynth();
        PDSynthInstrument *in = pd->sound->instrument->newInstrument();
        pd->sound->synth->setWaveform(sy, waves[i % 4]);
        pd->sound->synth->setAttackTime(sy, 0.005f);
        pd->sound->synth->setDecayTime(sy, 0.1f);
        pd->sound->synth->setSustainLevel(sy, 0.5f);
        pd->sound->synth->setReleaseTime(sy, 0.1f);
        pd->sound->instrument->addVoice(in, sy, 0, 127, 0);
        pd->sound->instrument->setVolume(in, 0.25f, 0.25f);
        pd->sound->track->setInstrument(tr, in);
        seq_inst[seq_tracks] = in;
        seq_synth[seq_tracks] = sy;
        seq_tracks++;
    }
    if (loop) sq->setLoops(music_seq, 0, (int)sq->getLength(music_seq), 0);
    sq->play(music_seq, NULL, NULL);
    return 1;
}

int plat_music_play(const char *name, int loop, uint32_t start_ms)
{
    char path[64];
    plat_music_stop();
    snprintf(path, sizeof path, "mus/%s", name);
    if (music_fp && pd->sound->fileplayer->loadIntoPlayer(music_fp, path)) {
        pd->sound->fileplayer->setVolume(music_fp, 1.0f, 1.0f);
        if (start_ms) pd->sound->fileplayer->setOffset(music_fp, (float)start_ms / 1000.0f);
        if (pd->sound->fileplayer->play(music_fp, loop ? 0 : 1)) return 1;
    }
    snprintf(path, sizeof path, "mid/%s.mid", name);
    if (file_exists(path)) return play_midi(path, loop);
    return 0;
}

int plat_music_playing(void)
{
    if (music_seq) return pd->sound->sequence->isPlaying(music_seq);
    return music_fp ? pd->sound->fileplayer->isPlaying(music_fp) : 0;
}

uint32_t plat_music_position(void)
{
    if (music_seq || !music_fp || !pd->sound->fileplayer->isPlaying(music_fp)) return 0;
    return (uint32_t)(pd->sound->fileplayer->getOffset(music_fp) * 1000.0f);
}
