/** @file test_gif_clock.c @brief Checks fractional delays and repeats GIF without clock/window. */
#include <tactik/core/tkui_gif_clock.h>
#include <tactik/core/tkui_image_decode.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Logs the error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param text Borrowed expression for diagnostics; not NULL.
 * @param line Source line number.
 * @return Returns nothing; failures increase when failed.
 */
static void check(int condition, const char *text, int line)
{
    if (!condition)
    {
        fprintf(stderr, "%d: %s\n", line, text);
        ++failures;
    }
}

/** @brief Tests the expression once, keeping the original diagnostic string. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Checks upward rounding, full uint32_t and fractional retention when speed changes.
 * @return Returns nothing; windows, sleep, and frame model are not required.
 */
static void delays(void)
{
    const uint32_t values[] = { 0, 1, 99, 100, 3101, 65535000, UINT32_MAX };
    tkui_gif_state state = { 0 };
    size_t index;
    int speed;
    for (index = 0; index < sizeof(values) / sizeof(values[0]); ++index)
    {
        for (speed = 1; speed <= 10000; ++speed)
        {
            uint32_t delay = tkui_core_gif_delay(values[index], speed);
            CHECK((uint64_t)delay * (unsigned)speed >= values[index]);
            CHECK(!delay || (uint64_t)(delay - 1) * (unsigned)speed < values[index]);
        }
    }
    CHECK(tkui_core_gif_delay(100, 0) == 0);
    CHECK(tkui_core_gif_delay(100, -1) == 0);
    CHECK(tkui_core_gif_delay(100, 10001) == 0);
    state.speed_percent = 333;
    state.remaining_delay_units = 3101;
    CHECK(tkui_core_gif_consume(&state, 0) && state.remaining_delay_ms == 10);
    CHECK(tkui_core_gif_consume(&state, 1) && state.remaining_delay_units == 2768 &&
          state.remaining_delay_ms == 9);
    state.speed_percent = 1;
    CHECK(tkui_core_gif_consume(&state, 0) && state.remaining_delay_ms == 2768);
    state.speed_percent = 10000;
    CHECK(tkui_core_gif_consume(&state, 0) && state.remaining_delay_ms == 1 &&
          state.remaining_delay_units == 2768);
    CHECK(tkui_core_gif_consume(&state, 1) && !state.remaining_delay_units &&
          !state.remaining_delay_ms);
    state.remaining_delay_units = UINT32_MAX;
    CHECK(tkui_core_gif_consume(&state, UINT32_MAX) && !state.remaining_delay_units);
    state.speed_percent = 1;
    state.remaining_delay_units = UINT32_MAX;
    CHECK(tkui_core_gif_consume(&state, UINT32_MAX - 1) && state.remaining_delay_units == 1 &&
          state.remaining_delay_ms == 1);
}

/**
 * @brief Checks for finite/infinite displays, last frame and independence from pixel data.
 * @return Does not return anything; the model and frames are borrowed from the stack without transferring ownership.
 */
static void cycles(void)
{
    tkui_decoded_gif_frame frames[2] = { { NULL, 40 }, { NULL, 70 } };
    tkui_decoded_gif data = { frames, 2, 2, 1, 1 };
    tkui_gif_state state = { 0 };
    unsigned index;
    state.data = &data;
    state.speed_percent = 333;
    state.requested_playback_state = TKUI_ANIMATION_PLAYING;
    CHECK(tkui_core_gif_reset_delay(&state) && state.remaining_delay_units == 4000 &&
          state.remaining_delay_ms == 13);
    CHECK(tkui_core_gif_advance(&state) == 1 && state.frame_index == 1 &&
          state.remaining_delay_units == 7000 && state.remaining_delay_ms == 22);
    CHECK(tkui_core_gif_advance(&state) == 1 && !state.frame_index && state.completed_plays == 1);
    CHECK(tkui_core_gif_advance(&state) == 1 && state.frame_index == 1);
    CHECK(tkui_core_gif_consume(&state, 22));
    CHECK(tkui_core_gif_advance(&state) == 0 && state.frame_index == 1 &&
          state.completed_plays == 2 && state.playback_finished &&
          state.requested_playback_state == TKUI_ANIMATION_STOPPED);
    CHECK(tkui_core_gif_advance(&state) == 0 && state.completed_plays == 2);
    data.total_plays = UINT_MAX;
    state.completed_plays = UINT_MAX - 1;
    CHECK(tkui_core_gif_advance(&state) == 0 && state.completed_plays == UINT_MAX);
    CHECK(tkui_core_gif_advance(&state) == 0 && state.completed_plays == UINT_MAX);
    data.total_plays = 0;
    state.completed_plays = 0;
    state.playback_finished = 0;
    state.requested_playback_state = TKUI_ANIMATION_PLAYING;
    for (index = 0; index < 100000; ++index)
    {
        CHECK(tkui_core_gif_advance(&state) == 1 && !state.completed_plays &&
              !state.playback_finished && state.requested_playback_state == TKUI_ANIMATION_PLAYING);
    }
    CHECK(state.frame_index == 1 && state.data == &data && !frames[0].pixels && !frames[1].pixels);
    frames[1].delay = 0;
    CHECK(tkui_core_gif_reset_delay(&state) && !state.remaining_delay_units &&
          !state.remaining_delay_ms);
    frames[1].delay = UINT32_MAX / 100;
    state.speed_percent = 1;
    CHECK(tkui_core_gif_reset_delay(&state) &&
          state.remaining_delay_units == (UINT32_MAX / 100) * 100u &&
          state.remaining_delay_ms == state.remaining_delay_units);
}

/**
 * @brief Checks the atomic failure for incorrect next frame speed/model/index/delay.
 * @return Returns nothing; incorrect entries are saved as bits, pixels are not renamed.
 */
static void invalid(void)
{
    tkui_decoded_gif_frame frames[2] = { { NULL, 40 }, { NULL, 70 } };
    tkui_decoded_gif data = { frames, 2, 0, 1, 1 };
    tkui_gif_state state = { 0 }, previous;
    int operation;
    CHECK(!tkui_core_gif_consume(NULL, 10));
    CHECK(!tkui_core_gif_reset_delay(NULL));
    CHECK(tkui_core_gif_advance(NULL) == -1);
    for (operation = 0; operation < 7; ++operation)
    {
        state.data = &data;
        data.frames = frames;
        data.count = 2;
        state.frame_index = 0;
        state.speed_percent = 100;
        frames[0].delay = frames[1].delay = 40;
        if (operation == 0)
        {
            state.data = NULL;
        }
        else if (operation == 1)
        {
            data.frames = NULL;
        }
        else if (operation == 2)
        {
            data.count = 0;
        }
        else if (operation == 3)
        {
            state.frame_index = 2;
        }
        else if (operation == 4)
        {
            state.speed_percent = 0;
        }
        else if (operation == 5)
        {
            state.speed_percent = 10001;
        }
        else
        {
            frames[0].delay = frames[1].delay = UINT32_MAX;
        }
        previous = state;
        CHECK(!tkui_core_gif_reset_delay(&state) && !memcmp(&state, &previous, sizeof(state)));
        CHECK(tkui_core_gif_advance(&state) == -1 && !memcmp(&state, &previous, sizeof(state)));
        if (operation == 4 || operation == 5)
        {
            CHECK(!tkui_core_gif_consume(&state, UINT32_MAX) &&
                  !memcmp(&state, &previous, sizeof(state)));
        }
    }
}

/**
 * @brief Runs deterministic checks of the GIF common logic without the system clock.
 * @return 0 on success, otherwise 1; resources are not allocated or transferred to ownership.
 */
int main(void)
{
    delays();
    cycles();
    invalid();
    return failures ? 1 : 0;
}
