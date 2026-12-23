/*
 * boards.h - Auto-generated ChromeOS CRAS speaker profiles for Comet Lake (Hatch) Chromebooks
 * Extracted directly from ChromeOS recovery image /etc/cras/<board>/{dsp.ini,sof-rt5682}.
 * Board 0 (jinlon) is hardware-verified; boards 1..5 are identical-hardware Hatch siblings (experimental).
 */
#pragma once

namespace jinlon {

struct BoardDrcBand {
    float threshDb, kneeDb, ratio, attackSec, releaseSec, boostDb;
};

struct BoardEqStage {
    int type;   // 0=none, 1=lowpass, 2=highpass, 4=lowshelf, 5=highshelf, 6=peaking
    float freq, q, gainDb;
};

struct BoardProfile {
    const char* name;
    float dbAt100;
    float fLowMid, fMidHigh;
    BoardDrcBand drc[3];
    int numEqL, numEqR;
    BoardEqStage eqL[10];
    BoardEqStage eqR[10];
};

static constexpr int kNumBoards = 6;
static const BoardProfile kBoards[kNumBoards] = {
    // jinlon (db_at_100 = -4.5 dB, DRC 400 / 1000 Hz, EQ L=7 R=8)
    { "jinlon", -4.5f, 400.0f, 1000.0f,
      { { -14.0f, 3.0f, 20.0f, 0.001f, 0.1f, 2.0f }, { -22.0f, 30.0f, 6.0f, 0.003f, 0.25f, -1.0f }, { -28.0f, 30.0f, 4.0f, 0.003f, 0.25f, 0.5f } },
      7, 8,
      { { 2, 150.0f, 0.0f, 0.0f }, { 6, 590.0f, 2.0f, -3.2f }, { 6, 2800.0f, 2.0f, -6.0f }, { 6, 6750.0f, 1.8f, 2.1f }, { 6, 10700.0f, 2.0f, -3.7f }, { 6, 1870.0f, 5.0f, -9.0f }, { 6, 850.0f, 3.5f, -3.8f } },
      { { 2, 150.0f, 0.0f, 0.0f }, { 6, 590.0f, 2.0f, -3.2f }, { 6, 2800.0f, 2.0f, -6.0f }, { 6, 6750.0f, 1.8f, 2.1f }, { 6, 10700.0f, 2.0f, -3.7f }, { 5, 4800.0f, 1.0f, 1.5f }, { 6, 1870.0f, 5.0f, -9.0f }, { 6, 850.0f, 3.5f, -3.8f } }
    },
    // akemi (db_at_100 = -3.5 dB, DRC 1000 / 7000 Hz, EQ L=2 R=2)
    { "akemi", -3.5f, 1000.0f, 7000.0f,
      { { -24.0f, 30.0f, 12.0f, 0.003f, 0.25f, 0.0f }, { -24.0f, 30.0f, 12.0f, 0.003f, 0.25f, 2.0f }, { -24.0f, 30.0f, 12.0f, 0.003f, 0.25f, 0.0f } },
      2, 2,
      { { 2, 350.0f, 0.0f, 0.0f }, { 6, 1200.0f, 1.0f, -2.0f } },
      { { 2, 350.0f, 0.0f, 0.0f }, { 6, 1200.0f, 1.0f, -2.0f } }
    },
    // dragonair (db_at_100 = -4.5 dB, DRC 600 / 2000 Hz, EQ L=8 R=8)
    { "dragonair", -4.5f, 600.0f, 2000.0f,
      { { -28.0f, 30.0f, 8.0f, 0.001f, 0.1f, 2.0f }, { -28.0f, 30.0f, 8.0f, 0.003f, 0.25f, 3.0f }, { -28.0f, 30.0f, 6.0f, 0.003f, 0.25f, 2.0f } },
      8, 8,
      { { 2, 150.0f, 0.0f, 0.0f }, { 6, 700.0f, 3.0f, -6.0f }, { 6, 1700.0f, 3.0f, -3.0f }, { 6, 8000.0f, 2.0f, -3.0f }, { 6, 450.0f, 3.0f, -2.0f }, { 6, 950.0f, 3.0f, -3.0f }, { 6, 880.0f, 3.0f, -3.0f }, { 4, 350.0f, 0.0f, 4.0f } },
      { { 2, 150.0f, 0.0f, 0.0f }, { 6, 700.0f, 3.0f, -6.0f }, { 6, 1700.0f, 3.0f, -3.0f }, { 6, 8000.0f, 2.0f, -3.0f }, { 6, 450.0f, 3.0f, -2.0f }, { 6, 950.0f, 2.0f, -3.0f }, { 6, 880.0f, 3.0f, -3.0f }, { 4, 350.0f, 0.0f, 4.0f } }
    },
    // dratini (db_at_100 = -4.5 dB, DRC 600 / 2000 Hz, EQ L=6 R=6)
    { "dratini", -4.5f, 600.0f, 2000.0f,
      { { -28.0f, 30.0f, 8.0f, 0.001f, 0.1f, 1.0f }, { -28.0f, 30.0f, 8.0f, 0.003f, 0.25f, 2.0f }, { -28.0f, 30.0f, 6.0f, 0.003f, 0.25f, 1.0f } },
      6, 6,
      { { 2, 120.0f, 0.0f, 0.0f }, { 6, 650.0f, 3.0f, -6.0f }, { 6, 1050.0f, 3.0f, -3.0f }, { 6, 900.0f, 0.6f, 3.0f }, { 6, 3500.0f, 3.0f, -3.0f }, { 6, 9000.0f, 3.0f, -3.0f } },
      { { 2, 120.0f, 0.0f, 0.0f }, { 6, 650.0f, 3.0f, -6.0f }, { 6, 1050.0f, 3.0f, -3.0f }, { 6, 900.0f, 0.6f, 3.0f }, { 6, 3500.0f, 3.0f, -3.0f }, { 6, 9000.0f, 3.0f, -2.0f } }
    },
    // kindred (db_at_100 = -5.1 dB, DRC 900 / 10000 Hz, EQ L=8 R=8)
    { "kindred", -5.1f, 900.0f, 10000.0f,
      { { -35.0f, 24.0f, 12.0f, 0.003f, 0.25f, -2.0f }, { -30.0f, 25.0f, 12.0f, 0.003f, 0.25f, 1.5f }, { -35.0f, 24.0f, 12.0f, 0.003f, 0.25f, 1.0f } },
      8, 8,
      { { 2, 450.0f, 0.0f, 0.0f }, { 6, 840.0f, 8.0f, -3.0f }, { 6, 1000.0f, 3.0f, -1.5f }, { 6, 2500.0f, 1.5f, 3.5f }, { 6, 4000.0f, 3.0f, -3.0f }, { 6, 5000.0f, 3.0f, 3.0f }, { 6, 7000.0f, 3.0f, -5.0f }, { 1, 19500.0f, 2.0f, 2.5f } },
      { { 2, 450.0f, 0.0f, -5.0f }, { 6, 840.0f, 8.0f, -3.0f }, { 6, 1000.0f, 3.0f, -1.5f }, { 6, 2500.0f, 1.5f, 3.5f }, { 6, 4000.0f, 3.0f, -3.0f }, { 6, 5000.0f, 3.0f, 3.0f }, { 6, 7000.0f, 3.0f, -5.0f }, { 1, 19500.0f, 2.0f, 2.5f } }
    },
    // kled (db_at_100 = -5.1 dB, DRC 200 / 2000 Hz, EQ L=4 R=4)
    { "kled", -5.1f, 200.0f, 2000.0f,
      { { -24.0f, 24.0f, 12.0f, 0.003f, 0.25f, -1.0f }, { -24.0f, 30.0f, 12.0f, 0.003f, 0.25f, 0.0f }, { -24.0f, 30.0f, 12.0f, 0.003f, 0.25f, 0.0f } },
      4, 4,
      { { 2, 350.0f, 0.0f, 0.0f }, { 6, 800.0f, 2.0f, -10.0f }, { 6, 4000.0f, 3.0f, -5.0f }, { 6, 3150.0f, 3.0f, -4.0f } },
      { { 2, 350.0f, 0.0f, -5.0f }, { 6, 800.0f, 2.0f, -10.0f }, { 6, 4000.0f, 3.0f, -5.0f }, { 6, 3150.0f, 3.0f, -4.0f } }
    },
};

} // namespace jinlon
