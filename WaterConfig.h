// Shared by the host and the shader compiler. Units are metres.
#define LONG_COUNT 160
#define CHOP_COUNT 80
#define FINE_COUNT 64
#define FIELD_SIZE 1536
#define LONG_STEP 1.0f
#define CHOP_STEP 0.25f
#define FINE_STEP 0.078125f
#define SNAP_CELLS 16
#define SET_SLOTS 3
// Heading in radians for the home school and its tracking camera.
#define SCHOOL_ANGLE(t) (1.38f-(t)*.173f)
#define JELLY_X(t) (-2.6f+3.f*sin((t)*.115f))
#define JELLY_Z(t) (6.6f+2.6f*sin((t)*.084f))
#define BELL_COLS 96
#define BELL_ROWS 24
#define ARM_STEPS 48
#define ARM_COUNT 24
#define JELLY_QUADS (BELL_COLS*BELL_ROWS+ARM_COUNT*ARM_STEPS)
