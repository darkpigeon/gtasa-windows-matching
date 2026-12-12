// The pads' own button glyphs in the game's prompts (#5634): not PC's. PC names a pad's button in a `~k~~ACTION~` key
// token as "JOY3" whatever the pad. Here, while a game controller is the device last used, the token becomes a glyph
// token that CFont draws inline as a sprite: Xbox's coloured letters, PlayStation's symbols, a Switch pad's letters...
// The family comes from SDL (pads.h's PortPadFamily), on every platform.
//
// A glyph token is three characters, `~` + (PAD_GLYPH_TOKEN_FIRST + the glyph) + `~`, as PC's PS2 button tokens
// (`~x~`, `~<~`) are, so CFont's wrapping and its buffer treat it as one of those. It names the button (SDL's A, the
// left trigger...), not the family: the family is the one last used when it's drawn.
//
// The glyphs are models/padbtns.txd, drawn by tools/pad-glyphs.py and shipped with the data files (sa_data_files).
// Without that file the prompts keep PC's text names, and so does the keyboard.
#pragma once

#include "../Core/controllerconfig.h"

class CRect;

// the glyphs, each a 64 x 64 cell of a family's texture in this order (tools/pad-glyphs.py's GLYPHS). The first 16 are
// pads.h's PortPadButton's, in its order
enum
{
    PAD_GLYPH_FACE_A,
    PAD_GLYPH_FACE_B,
    PAD_GLYPH_FACE_X,
    PAD_GLYPH_FACE_Y,
    PAD_GLYPH_LSHOULDER,
    PAD_GLYPH_RSHOULDER,
    PAD_GLYPH_LTRIGGER,
    PAD_GLYPH_RTRIGGER,
    PAD_GLYPH_LSTICK_PRESS,
    PAD_GLYPH_RSTICK_PRESS,
    PAD_GLYPH_BACK,
    PAD_GLYPH_START,
    PAD_GLYPH_DPAD_UP,
    PAD_GLYPH_DPAD_DOWN,
    PAD_GLYPH_DPAD_LEFT,
    PAD_GLYPH_DPAD_RIGHT,
    PAD_GLYPH_LSTICK,
    PAD_GLYPH_LSTICK_UP,
    PAD_GLYPH_LSTICK_DOWN,
    PAD_GLYPH_LSTICK_LEFT,
    PAD_GLYPH_LSTICK_RIGHT,
    PAD_GLYPH_RSTICK,
    PAD_GLYPH_RSTICK_UP,
    PAD_GLYPH_RSTICK_DOWN,
    PAD_GLYPH_RSTICK_LEFT,
    PAD_GLYPH_RSTICK_RIGHT,
    PAD_GLYPH_TOUCHPAD,
    NUM_PAD_GLYPHS
};

// a glyph token's middle character: this plus the glyph (bytes no GXT token uses)
#define PAD_GLYPH_TOKEN_FIRST 0x80

class CPadGlyphs
{
public:
    // models/padbtns.txd, when it's there (CFont::Initialise), and let go of (CFont::Shutdown)
    static void Initialise();
    static void Shutdown();

    // Once a frame, after the pads and the keyboard are read (CPad::UpdatePads): a pad's button pressed, or a stick
    // or trigger pushed past half, makes the prompts the pad's glyphs; a key, a mouse button or the mouse moved makes
    // them PC's names again
    static void UpdatePromptDevice();

    // The glyph token for an action's pad binding, when the prompts are a game controller's: its joypad button, or for
    // the moves that are the sticks' on a pad (GO_LEFT, VEHICLE_STEER_UP, the turret...) the stick's direction. False
    // when the keyboard and mouse were used last, the pad isn't a game controller, or the glyphs aren't loaded
    static bool GetPromptToken(e_ControllerAction Action, char *pToken);
    // The glyph token for a joypad button (1 to 16, as the bindings count them) of the first pad, while it's a game
    // controller and whatever was used last: Controller Setup's joypad column. False when there's none
    static bool GetJoyButtonToken(Int32 JoyButton, char *pToken);

    // A glyph's width at a text's ScaleY: square on the screen, as high as PC's PS2 symbols (CFont's BUTTON_SPRITE_TOP
    // to _BOTTOM). Widescreen's centred 2D (CSprite2d::ms_fScreenXScale, #5554) narrows every x, the text's included,
    // so the glyph is that much wider before it
    static float Width(float ScaleY);
    // the glyph of a glyph token's middle character, or -1 when it isn't one
    static Int32 GlyphOfToken(UInt8 Character);
    // a glyph drawn in RECT, at that alpha, from the family last used (CFont::PrintChar)
    static void Draw(Int32 Glyph, const CRect &Rect, UInt8 Alpha);
};
