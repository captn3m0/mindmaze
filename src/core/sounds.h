#ifndef MM_SOUNDS_H
#define MM_SOUNDS_H

// Sound effect names from the exe's table at 0x51d330, indexed by the SND_ ids in audio.h
static const char *const sound_names[] = {
    "AMB1", "AMB10", "AMB11", "AMB12", "AMB13", "AMB14", "AMB15", "AMB16", "AMB17",
    "AMB18", "AMB19", "AMB2", "AMB20", "AMB21", "AMB22", "AMB23", "AMB3", "AMB4",
    "AMB5", "AMB6", "AMB7", "AMB8", "AMB9", "BIRDS", "DOOROPEN", "FOOT1", "FOOT2",
    "FOOT3", "FOOT4", "FOOT5", "KNOCK", "MATCH1", "MATCH2", "RIGHT", "WRONG",
};

enum { SOUND_COUNT = (int)(sizeof sound_names / sizeof *sound_names) };

#endif
