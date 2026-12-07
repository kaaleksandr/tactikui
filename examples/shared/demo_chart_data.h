/** @file demo_chart_data.h @brief Shared chart samples for the C and C++ galleries. */
#ifndef TACTIK_DEMO_CHART_DATA_H
#define TACTIK_DEMO_CHART_DATA_H

#include <tactik/tui.h>
#include <math.h>

enum
{
    DEMO_CHART_MONTHS = 6
};

static const char *const demo_chart_months[DEMO_CHART_MONTHS] = { "Jan", "Feb", "Mar",
                                                                  "Apr", "May", "Jun" };
static const double demo_chart_actual[] = { 26, 34, 30, 48, 42, 59 };
static const double demo_chart_previous[] = { 18, 24, 28, 33, 37, 45 };
static const double demo_chart_target[] = { 28, 32, 36, 44, 49, 60 };
static const double demo_chart_north_change[] = { -10, -5, NAN, 8, 3, 10 };
static const double demo_chart_south_change[] = { -6, 4, NAN, 5, -4, 6 };
static const tkui_chart_series demo_chart_volume[] = {
    { TKUI_CHART_BAR, "This year", demo_chart_actual, 0, 0 },
    { TKUI_CHART_BAR, "Last year", demo_chart_previous, 0, 0 },
    { TKUI_CHART_LINE, "Target", demo_chart_target, 0, 0 }
};
static const tkui_chart_reference_band demo_chart_volume_bands[] = { { 20, 30, 0xC27420, 1 },
                                                                     { 40, 55, 0, 0 } };
static const tkui_chart_series demo_chart_balance[] = {
    { TKUI_CHART_BAR, "North", demo_chart_north_change, 0, 0 },
    { TKUI_CHART_BAR, "South", demo_chart_south_change, 0, 0 }
};
static const unsigned int demo_chart_balance_stacks[] = { 1, 1 };
static const tkui_chart_series demo_chart_north_trend[] = {
    { TKUI_CHART_AREA, "North", demo_chart_north_change, 0, 0 }
};

#endif
