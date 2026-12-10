/**
 * @file tkui_theme.c
 * @brief Common palettes, contrast, parameters and structural check of the theme without a window system.
 * @note Compatible structures use wchar_t without assumption of its size; the code does not
 * decode Unicode, but checks limited arrays and numeric fields.
 */
#include "tkui_theme.h"
#include "tkui_limits.h"
#include <string.h>
#include <wchar.h>

/**
 * @brief Blend states, skipping arithmetic on the fixed ends of the transition.
 * @param base Base RGB color, alpha is ignored.
 * @param overlay RGB overlay color, alpha is ignored.
 * @param amount Verified overlay percentage 0..255.
 * @return Mixed RGB color with rounding down each channel.
 */
tkui_color tkui_core_color_mix(tkui_color base, tkui_color overlay, unsigned amount)
{
    tkui_color result = 0;
    int shift;
    /* At rest most of the hover/pressed channels are zero; alpha is contractually discarded in the
       fast path as in the normal mixing of each channel. */
    if (amount == 0)
    {
        return base & 0xffffffu;
    }
    if (amount == 255)
    {
        return overlay & 0xffffffu;
    }
    for (shift = 0; shift <= 16; shift += 8)
    {
        unsigned first = (base >> shift) & 255u;
        unsigned second = (overlay >> shift) & 255u;
        result |= (tkui_color)((first * (255 - amount) + second * amount) / 255) << shift;
    }
    return result;
}

/**
 * @brief Selects a semantic readable color without changing the user style.
 * @param theme Borrowed resolved topic; not NULL.
 * @param high_contrast A non-zero value prohibits fallback to non-system black/white.
 * @param requested The RGB color to be checked.
 * @param background RGB surface.
 * @param minimum Positive end contrast ratio.
 * @return Requested either appropriate text/black/white; in HC best of text/accent_text.
 */
tkui_color tkui_core_contrast_color(const tkui_theme *theme,
                                    int high_contrast,
                                    tkui_color requested,
                                    tkui_color background,
                                    double minimum)
{
    tkui_color alternative = theme->text;
    if (tkui_color_contrast(requested, background) >= minimum)
    {
        return requested;
    }
    if (high_contrast)
    {
        if (tkui_color_contrast(theme->accent_text, background) >
            tkui_color_contrast(alternative, background))
        {
            alternative = theme->accent_text;
        }
        return alternative;
    }
    if (tkui_color_contrast(alternative, background) >= minimum)
    {
        return alternative;
    }
    return tkui_color_contrast(0, background) > tkui_color_contrast(0xffffffu, background)
               ? 0
               : 0xffffffu;
}

/**
 * @brief Preserves the error frame distinguishability, including the arbitrary user interface.
 * @param error The semantic RGB error color of the effective theme.
 * @param surface RGB color of the surface under the frame.
 * @param high_contrast A non-zero value prevents the system color from being replaced.
 * @return Error when contrast is 3:1 or high contrast, otherwise the most contrasting black/white.
 */
tkui_color tkui_core_validation_border_color(tkui_color error,
                                             tkui_color surface,
                                             int high_contrast)
{
    if (high_contrast || tkui_color_contrast(error, surface) >= 3.0)
    {
        return error;
    }
    return tkui_color_contrast(0, surface) > tkui_color_contrast(0xffffff, surface) ? 0 : 0xffffff;
}

/**
 * @brief Selects a light version of the standard blue palette.
 * @param theme Output settings without ownership transfer; if NULL, the call does not change anything.
 * @return Returns nothing; saves the colors and sizes of the finished theme.
 */
void tkui_theme_light(tkui_theme *theme)
{
    tkui_theme_resolve_preset(theme, TKUI_THEME_BLUE, TKUI_THEME_MODE_LIGHT, 0);
}

/**
 * @brief Selects a dark version of the default blue palette.
 * @param theme Output settings without ownership transfer; if NULL, the call does not change anything.
 * @return Returns nothing; saves the colors and sizes of the finished theme.
 */
void tkui_theme_dark(tkui_theme *theme)
{
    tkui_theme_resolve_preset(theme, TKUI_THEME_BLUE, TKUI_THEME_MODE_DARK, 0);
}

/** @brief The colors of the ready palette without the general sizes and font settings. */
typedef struct tkui_preset_palette
{
    tkui_color background, surface, text, muted, border;
    tkui_color accent, accent_text, hover, pressed, disabled, focus;
    tkui_color surface_raised, control_border;
} tkui_preset_palette;

/**
 * @brief Combines palette, surface layer separation and common metrics of ready-made themes.
 * @param theme Destination without ownership transfer; NULL returns an error.
 * @param preset One of the built-in palettes in [TKUI_THEME_GOLD, TKUI_THEME_PRESET_COUNT).
 * @param mode Light, dark or adapter-transmitted system variant.
 * @param system_dark A non-zero value indicates a dark system theme; read only for SYSTEM.
 * @return TKUI_OK when writing the theme, otherwise TKUI_ERROR_ARGUMENT without changes.
 */
tkui_status tkui_theme_resolve_preset(tkui_theme *theme,
                                      tkui_theme_preset preset,
                                      tkui_theme_mode mode,
                                      int system_dark)
{
    static const wchar_t family[] = L"Segoe UI";
    static const tkui_preset_palette palettes[TKUI_THEME_PRESET_COUNT][2] = {
        /* Golden palette: light and dark variants. */
        { { 0xf3f3f2,
            0xfbfaf8,
            0x2c2b28,
            0x6b6962,
            0xd5d2ca,
            0x946b16,
            0xffffff,
            0x8a6314,
            0x7f5a10,
            0xe1ded6,
            0xb08021,
            0xffffff,
            0x888378 },
          { 0x242321,
            0x2d2c29,
            0xf4f2ed,
            0xb8b4aa,
            0x56534d,
            0xe7b84f,
            0x21190f,
            0xedc362,
            0xd5a840,
            0x3f3d37,
            0xedc45d,
            0x373632,
            0x918b7e } },
        /* In Cupertino style, the background separates the light groups and the raised dark surfaces. The
         * fields have their own contrasting frame, the dividers remain a soft neutral gray. */
        { { 0xf2f2f7,
            0xfcfcfe,
            0x1c1c1e,
            0x636366,
            0xd1d1d6,
            0x0066d6,
            0xffffff,
            0x005fc7,
            0x0053ae,
            0xe5e5ea,
            0x0070e0,
            0xffffff,
            0x86868b },
          { 0x141416,
            0x1c1c1e,
            0xf5f5f7,
            0xaeaeb2,
            0x3a3a3c,
            0x409cff,
            0x081828,
            0x5aabff,
            0x308cea,
            0x363638,
            0x64b1ff,
            0x2c2c2e,
            0x8e8e93 } },
        /* Turquoise palette: light and dark variants. */
        { { 0xf1f4f4,
            0xf9fbfb,
            0x283438,
            0x616f73,
            0xd0d9da,
            0x007b83,
            0xffffff,
            0x00727a,
            0x006970,
            0xdce3e4,
            0x0099a1,
            0xffffff,
            0x7d8b8d },
          { 0x202629,
            0x293236,
            0xf0f7f7,
            0xb1c0c3,
            0x4e6066,
            0x00b8bf,
            0x082b30,
            0x0cc3c9,
            0x00aab1,
            0x39464b,
            0x5cdee1,
            0x343e42,
            0x8aa0a7 } },
        /* Olive palette: light and dark variants. */
        { { 0xf3f3f0,
            0xfbfbf8,
            0x2c302a,
            0x676e62,
            0xd3d6cb,
            0x59673b,
            0xffffff,
            0x526036,
            0x4b5831,
            0xdfe1d8,
            0x73864b,
            0xffffff,
            0x818977 },
          { 0x232621,
            0x2c312a,
            0xf2f4ed,
            0xb8c1ae,
            0x565e50,
            0x879d52,
            0x11170b,
            0x92a95d,
            0x7d924b,
            0x3c4337,
            0xc0d185,
            0x373d35,
            0x949f88 } },
        /* Red palette: light and dark variants. */
        { { 0xf5f2f1,
            0xfcf9f8,
            0x332b29,
            0x706864,
            0xdad0cd,
            0xb21f24,
            0xffffff,
            0xa61c21,
            0x96191e,
            0xe4ddd9,
            0xb21f24,
            0xffffff,
            0x8a817c },
          { 0x272324,
            0x322b2d,
            0xf8f2ef,
            0xc0b5b0,
            0x615250,
            0xcf2c30,
            0xffffff,
            0xc3292d,
            0xb42428,
            0x453b3c,
            0xef6568,
            0x3d3537,
            0x9f8d84 } },
        /* Tactical palette: light and dark variants. */
        { { 0xf1f3f6,
            0xfcfdff,
            0x18202b,
            0x535f70,
            0xcdd4de,
            0xb93800,
            0xffffff,
            0xbd3b00,
            0x973000,
            0xe0e5ec,
            0xb93800,
            0xe7ebf0,
            0x747e8f },
          { 0x0d0f12,
            0x161a20,
            0xf1f5f9,
            0x8b95a5,
            0x262c36,
            0xff5500,
            0x000000,
            0xff6b22,
            0xcc4400,
            0x303743,
            0xff883f,
            0x1e232b,
            0x818b9b } },
        /* Warm paper and deep teal in light mode, warm charcoal and pale teal in dark mode. */
        { { 0xebe5d8,
            0xefe9dd,
            0x25231d,
            0x5c574b,
            0xcac1b1,
            0x07515a,
            0xffffff,
            0x0b6066,
            0x063e45,
            0xd9d0c0,
            0x146b71,
            0xf5eee1,
            0x7f7263 },
          { 0x24211e,
            0x2d2925,
            0xf7eedf,
            0xc6bbaa,
            0x504840,
            0x74c9c4,
            0x102525,
            0x89d7cf,
            0x60b5af,
            0x484039,
            0xa5e1d8,
            0x36312c,
            0x9a8b7b } }
    };
    const tkui_preset_palette *palette;
    int dark;

    if (!theme || preset < TKUI_THEME_GOLD || preset >= TKUI_THEME_PRESET_COUNT ||
        mode < TKUI_THEME_MODE_SYSTEM || mode > TKUI_THEME_MODE_DARK)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    dark = mode == TKUI_THEME_MODE_DARK || (mode == TKUI_THEME_MODE_SYSTEM && system_dark);
    palette = &palettes[preset][dark];
    memset(theme, 0, sizeof(*theme));
    /* A slightly deeper dark background and light tabs separate the layers of the interface. Only the
       built-in presets are changed: explicit custom themes are not affected. */
    theme->background =
        dark ? tkui_core_color_mix(palette->background, 0, 20) : palette->background;
    theme->surface = dark ? palette->surface
                          : tkui_core_color_mix(palette->surface, palette->surface_raised, 96);
    theme->text = palette->text;
    theme->muted = palette->muted;
    theme->border = palette->border;
    theme->accent = palette->accent;
    theme->accent_text = palette->accent_text;
    theme->hover = palette->hover;
    theme->pressed = palette->pressed;
    theme->disabled = palette->disabled;
    theme->focus = palette->focus;
    theme->surface_raised = palette->surface_raised;
    theme->control_border = palette->control_border;
    theme->error = dark ? 0xff8a80 : 0xb42318;
    memcpy(theme->font_family, family, sizeof(family));
    theme->font_size = 14;
    theme->font_weight = 400;
    theme->spacing = 12;
    theme->control_height = 38;
    theme->radius = 10;

    if (preset == TKUI_THEME_TACTICAL)
    {
        /* Tactical specifies the final surface colors and an 8% panel outline. */
        theme->background = palette->background;
        theme->surface = palette->surface;
        theme->success = dark ? 0x10b981 : 0x047857;
        theme->shortcut_background = theme->surface_raised;
        theme->panel_border = dark ? 0x292c32 : 0xeaebee;
    }
    else if (preset == TKUI_THEME_NEUMORPHIC)
    {
        theme->background = palette->background;
        theme->surface = palette->surface;
        theme->error = dark ? 0xff9d95 : 0xa12828;
        theme->success = dark ? 0x85d4b8 : 0x17604f;
        theme->panel_border = dark ? 0x464039 : 0xd9cfbf;
        theme->shortcut_background = theme->surface_raised;
        theme->control_height = 36;
        theme->radius = 12;
        theme->surface_effect = TKUI_SURFACE_EFFECT_NEUMORPHIC;
    }
    return TKUI_OK;
}

/**
 * @brief Returns the persistent name of the ready palette.
 * @param preset A built-in preset identifier.
 * @return A borrowed wide name, or NULL for an invalid identifier.
 */
const wchar_t *tkui_theme_preset_name(tkui_theme_preset preset)
{
    static const wchar_t *const names[TKUI_THEME_PRESET_COUNT] = {
        L"Gold", L"Blue", L"Turquoise", L"Olive", L"Red", L"Tactical", L"Neumorphic"
    };
    if (preset < TKUI_THEME_GOLD || preset >= TKUI_THEME_PRESET_COUNT)
    {
        return NULL;
    }
    return names[preset];
}

/**
 * @brief Checks the completion of the family name within a fixed-size array.
 * @param family The TKUI_FONT_FAMILY_CAPACITY array of wide characters; NULL is not allowed.
 * @param allow_empty A non-zero value allows an empty name to inherit the family.
 * @return 1 for a valid string, otherwise 0; does not read outside the array.
 */
static int tkui_font_family_valid(const wchar_t *family, int allow_empty)
{
    int index;
    if (!allow_empty && !family[0])
    {
        return 0;
    }
    for (index = 0; index < TKUI_FONT_FAMILY_CAPACITY; ++index)
    {
        if (!family[index])
        {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Tests the structure of the theme before changing the resources or the application state.
 * @param theme Borrowed theme or NULL; colors have the old contract 0xRRGGBB.
 * @return 1 for valid metrics, surface effect and font family, otherwise 0; no data changes.
 */
int tkui_core_theme_valid(const tkui_theme *theme)
{
    return theme && tkui_font_family_valid(theme->font_family, 0) && theme->font_size >= 1 &&
           theme->font_size <= TKUI_MAX_FONT_SIZE_DIP && theme->spacing >= 0 &&
           theme->spacing <= TKUI_MAX_THEME_SPACING_DIP && theme->control_height >= 1 &&
           theme->control_height <= TKUI_MAX_CONTROL_HEIGHT_DIP && theme->radius >= 0 &&
           theme->radius <= TKUI_MAX_RADIUS_DIP && theme->font_weight >= 0 &&
           theme->font_weight <= 1000 && theme->font_italic >= 0 && theme->font_italic <= 1 &&
           theme->font_underline >= 0 && theme->font_underline <= 1 && theme->font_strikeout >= 0 &&
           theme->font_strikeout <= 1 &&
           (theme->surface_effect == TKUI_SURFACE_EFFECT_NONE ||
            theme->surface_effect == TKUI_SURFACE_EFFECT_NEUMORPHIC);
}

/**
 * @brief Checks only active style overrides, preserving inheritance of the rest.
 * @param style Borrowed style or NULL; an empty active font name indicates inheritance.
 * @return 1 if mask and values are allowed, otherwise 0; does not read fields outside the active mask.
 */
int tkui_core_style_valid(const tkui_style *style)
{
    if (!style || (style->override_mask & ~(unsigned)TKUI_STYLE_ALL))
    {
        return 0;
    }
    return (!(style->override_mask & TKUI_STYLE_FONT_SIZE) ||
            (style->font_size >= 1 && style->font_size <= TKUI_MAX_FONT_SIZE_DIP)) &&
           (!(style->override_mask & TKUI_STYLE_FONT_FAMILY) ||
            tkui_font_family_valid(style->font_family, 1)) &&
           (!(style->override_mask & TKUI_STYLE_FONT_WEIGHT) ||
            (style->font_weight >= 0 && style->font_weight <= 1000)) &&
           (!(style->override_mask & TKUI_STYLE_FONT_ITALIC) ||
            (style->font_italic >= 0 && style->font_italic <= 1)) &&
           (!(style->override_mask & TKUI_STYLE_FONT_UNDERLINE) ||
            (style->font_underline >= 0 && style->font_underline <= 1)) &&
           (!(style->override_mask & TKUI_STYLE_FONT_STRIKEOUT) ||
            (style->font_strikeout >= 0 && style->font_strikeout <= 1)) &&
           (!(style->override_mask & TKUI_STYLE_PADDING) ||
            (style->padding >= 0 && style->padding <= TKUI_MAX_LAYOUT_PADDING_DIP)) &&
           (!(style->override_mask & TKUI_STYLE_RADIUS) ||
            (style->radius >= 0 && style->radius <= TKUI_MAX_RADIUS_DIP));
}

/**
 * @brief Compares only the font settings selected by style masks.
 * @param left First allowed style; NULL is not allowed, ownership is not passed.
 * @param right Second allowed style; NULL is not allowed, ownership is not passed.
 * @return 1 if font masks and their values are equal, otherwise 0.
 */
int tkui_core_style_fonts_equal(const tkui_style *left, const tkui_style *right)
{
    unsigned mask = left->override_mask & TKUI_STYLE_FONT;
    return mask == (right->override_mask & TKUI_STYLE_FONT) &&
           (!(mask & TKUI_STYLE_FONT_SIZE) || left->font_size == right->font_size) &&
           (!(mask & TKUI_STYLE_FONT_FAMILY) ||
            wcscmp(left->font_family, right->font_family) == 0) &&
           (!(mask & TKUI_STYLE_FONT_WEIGHT) || left->font_weight == right->font_weight) &&
           (!(mask & TKUI_STYLE_FONT_ITALIC) || left->font_italic == right->font_italic) &&
           (!(mask & TKUI_STYLE_FONT_UNDERLINE) || left->font_underline == right->font_underline) &&
           (!(mask & TKUI_STYLE_FONT_STRIKEOUT) || left->font_strikeout == right->font_strikeout);
}

/**
 * @brief Compares only layout fields selected with the same mask, including the entire font.
 * @param left The first style to be compared.
 * @param right The second style to be compared.
 * @return 1 if masks and their style values are equal, otherwise 0.
 */
int tkui_core_styles_equal(const tkui_style *left, const tkui_style *right)
{
    unsigned mask = left->override_mask;
    return mask == right->override_mask &&
           (!(mask & TKUI_STYLE_BACKGROUND) || left->background == right->background) &&
           (!(mask & TKUI_STYLE_TEXT) || left->text == right->text) &&
           (!(mask & TKUI_STYLE_BORDER) || left->border == right->border) &&
           (!(mask & TKUI_STYLE_PADDING) || left->padding == right->padding) &&
           tkui_core_style_fonts_equal(left, right) &&
           (!(mask & TKUI_STYLE_RADIUS) || left->radius == right->radius);
}

/**
 * @brief Creates the initial placement settings for the item.
 * @return Adjustments with automatic sizes, no indentation and stretching.
 */
tkui_layout tkui_layout_default(void)
{
    tkui_layout layout;
    layout.width = layout.height = TKUI_AUTO;
    layout.min_width = layout.min_height = layout.grow = layout.padding = layout.gap = 0;
    return layout;
}

/**
 * @brief Calculates the relative brightness of sRGB color without the functions of the standard C library.
 * @param color The color is in the format 0x00RRGGBB.
 * @return Linear relative brightness from zero to one.
 * @note The table contains the linearization of all 256 values of the sRGB channel: c / 12.92
 * if c <= 0.04045, otherwise ((c + 0.055) / 1.055)^2.4, where c = byte / 255.
 */
static double tkui_theme_luminance(tkui_color color)
{
    static const double linear[256] = {
        0.0000000000000000,     0.00030352698354883752, 0.00060705396709767503,
        0.00091058095064651249, 0.0012141079341953501,  0.0015176349177441874,
        0.0018211619012930250,  0.0021246888848418626,  0.0024282158683907001,
        0.0027317428519395373,  0.0030352698354883748,  0.0033465357638991608,
        0.0036765073240474359,  0.0040247170184963066,  0.0043914420374102934,
        0.0047769534806937292,  0.0051815167023383860,  0.0056053916242027229,
        0.0060488330228570539,  0.0065120907925944752,  0.0069954101872653869,
        0.0074990320432261753,  0.0080231929853849943,  0.0085681256180693069,
        0.0091340587022207872,  0.0097212173202378491,  0.010329823029626936,
        0.010960094006488246,   0.011612245179743885,   0.012286488356915872,
        0.012983032342173012,   0.013702083047289686,   0.014443843596092545,
        0.015208514422912709,   0.015996293365509631,   0.016807375752887384,
        0.017641954488384078,   0.018500220128379697,   0.019382360956935723,
        0.020288563056652401,   0.021219010376003555,   0.022173884793387385,
        0.023153366178110410,   0.024157632448504756,   0.025186859627361630,
        0.026241221894849898,   0.027320891639074894,   0.028426039504420793,
        0.029556834437808800,   0.030713443732993635,   0.031896033073011532,
        0.033104766570885055,   0.034339806808682170,   0.035601314875020343,
        0.036889450401100039,   0.038204371595346502,   0.039546235276732837,
        0.040915196906853191,   0.042311410620809675,   0.043735029256973465,
        0.045186204385675541,   0.046665086336880095,   0.048171824226889419,
        0.049706565984127232,   0.051269458374043238,   0.052860647023180246,
        0.054480276442442369,   0.056128490049600091,   0.057805430191067229,
        0.059511238162981199,   0.061246054231617608,   0.063010017653167674,
        0.064803266692905773,   0.066625938643772892,   0.068478169844400166,
        0.070360095696595876,   0.072271850682317479,   0.074213568380149628,
        0.076185381481307851,   0.078187421805186327,   0.080219820314468324,
        0.082282707129814794,   0.084376211544148816,   0.086500462036549763,
        0.088655586285772942,   0.090841711183407683,   0.093058962846687451,
        0.095307466630964705,   0.097587347141862457,   0.099898728247113891,
        0.10224173308810132,    0.10461648409110419,    0.10702310297826761,
        0.10946171077829933,    0.11193242783690560,    0.11443537382697373,
        0.11697066775851084,    0.11953842798834562,    0.12213877222960187,
        0.12477181756095049,    0.12743768043564743,    0.13013647669036429,
        0.13286832155381798,    0.13563332965520566,    0.13843161503245183,
        0.14126329114027164,    0.14412847085805777,    0.14702726649759498,
        0.14995978981060856,    0.15292615199615017,    0.15592646370782740,
        0.15896083506088041,    0.16202937563911099,    0.16513219450166761,
        0.16826940018969075,    0.17144110073282259,    0.17464740365558504,
        0.17788841598362912,    0.18116424424986022,    0.18447499450044100,
        0.18782077230067787,    0.19120168274079138,    0.19461783044157580,
        0.19806931955994886,    0.20155625379439707,    0.20507873639031693,
        0.20863687014525575,    0.21223075741405523,    0.21586050011389926,
        0.21952619972926921,    0.22322795731680850,    0.22696587351009836,
        0.23074004852434915,    0.23455058216100522,    0.23839757381227100,
        0.24228112246555486,    0.24620132670783548,    0.25015828472995344,
        0.25415209433082675,    0.25818285292159582,    0.26225065752969623,
        0.26635560480286247,    0.27049779101306581,    0.27467731206038465,
        0.27889426347681040,    0.28314874042999211,    0.28744083772691748,
        0.29177064981753587,    0.29613827079832111,    0.30054379441577650,
        0.30498731406988627,    0.30946892281750854,    0.31398871337571754,
        0.31854677812509186,    0.32314320911295075,    0.32777809805654218,
        0.33245153634617935,    0.33716361504833037,    0.34191442490866092,
        0.34670405635502960,    0.35153259950043936,    0.35640014414594351,
        0.36130677978350950,    0.36625259559883949,    0.37123768047414912,
        0.37626212299090650,    0.38132601143253014,    0.38642943378704903,
        0.39157247774972326,    0.39675523072562685,    0.40197777983219579,
        0.40724021190173670,    0.41254261348390375,    0.41788507084813747,
        0.42326766998607168,    0.42869049661390662,    0.43415363617474895,
        0.43965717384091879,    0.44520119451622786,    0.45078578283822346,
        0.45641102318040466,    0.46207699965440707,    0.46778379611215898,
        0.47353149614800955,    0.47932018310082680,    0.48514994005607037,
        0.49102084984783562,    0.49693299506087041,    0.50288645803256871,
        0.50888132085493376,    0.51491766537652139,    0.52099557320435430,
        0.52711512570581309,    0.53327640401050524,    0.53947948901210718,
        0.54572446137018660,    0.55201140151200012,    0.55834038963426791,
        0.56471150570492923,    0.57112482946487308,    0.57758044042965062,
        0.58407841789116410,    0.59061884091933692,    0.59720178836376336,
        0.60382733885533779,    0.61049557080786476,    0.61720656241965111,
        0.62396039167507611,    0.63075713634614683,    0.63759687399403264,
        0.64447968197058214,    0.65140563741982416,    0.65837481727944847,
        0.66538729828227205,    0.67244315695768753,    0.67954246963309384,
        0.68668531243531350,    0.69387176129198991,    0.70110189193297312,
        0.70837577989168676,    0.71569350050648073,    0.72305512892196933,
        0.73046074009035367,    0.73791040877273084,    0.74540420954038744,
        0.75294221677607787,    0.76052450467529242,    0.76815114724750699,
        0.77582221831742360,    0.78353779152619352,    0.79129794033263023,
        0.79910273801440901,    0.80695225766925160,    0.81484657221610124,
        0.82278575439628354,    0.83076987677465464,    0.83879901174074001,
        0.84687323150985805,    0.85499260812423383,    0.86315721345410235,
        0.87136711919879717,    0.87962239688783173,    0.88792311788196632,
        0.89626935337426639,    0.90466117439114957,    0.91309865179341920,
        0.92158185627729461,    0.93011085837542373,    0.93868572845788800,
        0.94730653673319987,    0.95597335324928612,    0.96468624789446511,
        0.97344529039841254,    0.98225055033311715,    0.99110209711382979,
        1.0000000000000000
    };
    unsigned red = (color >> 16) & 255u;
    unsigned green = (color >> 8) & 255u;
    unsigned blue = color & 255u;

    return linear[red] * 0.2126 + linear[green] * 0.7152 + linear[blue] * 0.0722;
}

/**
 * @brief Calculates the contrast ratio of two opaque sRGB colors.
 * @param first The first color is in the format 0x00RRGGBB.
 * @param second The second color in the same format.
 * @return Coefficient from 1 to 21 by the formula (Lmax + 0.05) / (Lmin + 0.05).
 */
double tkui_color_contrast(tkui_color first, tkui_color second)
{
    double first_luminance = tkui_theme_luminance(first);
    double second_luminance = tkui_theme_luminance(second);

    if (first_luminance < second_luminance)
    {
        double temporary = first_luminance;
        first_luminance = second_luminance;
        second_luminance = temporary;
    }

    return (first_luminance + 0.05) / (second_luminance + 0.05);
}

/**
 * @brief Compares the layout values without dependence on the structure alignment.
 * @param first The first valid topic; not NULL, borrowed unchanged.
 * @param second Second valid topic; not NULL, borrowed unchanged.
 * @return 1 if colors, metrics, surface effect and font are equal, otherwise 0; no allocations.
 */
int tkui_core_themes_equal(const tkui_theme *first, const tkui_theme *second)
{
    if (first->background != second->background || first->surface != second->surface ||
        first->surface_raised != second->surface_raised || first->text != second->text ||
        first->muted != second->muted || first->border != second->border ||
        first->control_border != second->control_border || first->accent != second->accent ||
        first->accent_text != second->accent_text || first->hover != second->hover ||
        first->pressed != second->pressed || first->disabled != second->disabled ||
        first->focus != second->focus || first->error != second->error ||
        first->success != second->success || first->panel_border != second->panel_border ||
        first->shortcut_background != second->shortcut_background ||
        first->spacing != second->spacing || first->control_height != second->control_height ||
        first->radius != second->radius || first->surface_effect != second->surface_effect)
    {
        return 0;
    }
    return tkui_core_theme_fonts_equal(first, second);
}

/**
 * @brief Determines whether fonts can be preserved when changing themes with the previous DPI and color mode.
 * @param first Borrowed valid topic, not NULL.
 * @param second Borrowed valid topic, not NULL.
 * @return 1 if all parameters are equal, including the family up to the terminating NUL.
 */
int tkui_core_theme_fonts_equal(const tkui_theme *first, const tkui_theme *second)
{
    int i;
    if (first->font_size != second->font_size || first->font_weight != second->font_weight ||
        first->font_italic != second->font_italic ||
        first->font_underline != second->font_underline ||
        first->font_strikeout != second->font_strikeout)
    {
        return 0;
    }
    for (i = 0; i < TKUI_FONT_FAMILY_CAPACITY; ++i)
    {
        if (first->font_family[i] != second->font_family[i])
        {
            return 0;
        }
        if (!first->font_family[i])
        {
            break;
        }
    }
    return 1;
}

/**
 * @brief Ports the native selection of the muted focus contour to the common core.
 * @param theme Borrowed resolved topic, not NULL.
 * @param background RGB actual surface.
 * @param high_contrast A non-zero value prohibits system colors from being dimmed.
 * @return RGB outline; normal mode achieves contrast 3:1 with minimal blending.
 */
tkui_color tkui_core_focus_color(const tkui_theme *theme, tkui_color background, int high_contrast)
{
    tkui_color foreground = theme->focus;
    unsigned low = 0, high = 255;

    if (tkui_color_contrast(background, foreground) < 3.0)
    {
        foreground = tkui_color_contrast(background, theme->text) >
                             tkui_color_contrast(background, theme->accent_text)
                         ? theme->text
                         : theme->accent_text;
    }
    if (!high_contrast && tkui_color_contrast(background, foreground) < 3.0)
    {
        foreground =
            tkui_color_contrast(background, 0x000000) > tkui_color_contrast(background, 0xffffff)
                ? 0x000000
                : 0xffffff;
    }
    if (high_contrast)
    {
        return foreground;
    }

    /* Approach the shade to the surface to the minimum distinguishability of the frame. */
    while (low < high)
    {
        unsigned middle = (low + high) / 2;
        tkui_color candidate = tkui_core_color_mix(background, foreground, middle);

        if (tkui_color_contrast(background, candidate) >= 3.0)
        {
            high = middle;
        }
        else
        {
            low = middle + 1;
        }
    }
    return tkui_core_color_mix(background, foreground, low);
}
