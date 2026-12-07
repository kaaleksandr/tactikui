# Charts

Explore line, area, and column series on the same automatically scaled numeric axis.

![Zoom tab showing February through April with March pinned on a fixed numeric scale](demo.png)

| Tab | What to try |
| --- | --- |
| **Mixed** | Compare orders with a target line, a fixed benchmark, and shaded ranges at 20–30 and 40–55. Hover a month or select it with the keyboard to highlight the whole category. |
| **Columns** | Compare stacked changes by region. Positive values add above zero, and negative values add below zero. Both regions have missing values in March. |
| **Lines** | Compare the same values as lines with sample markers and custom colors. Hover over March to see how a category with only `NaN` values appears in the details. |
| **Area** | Compare North's area series with South's line. The shade follows North to zero on either side of the baseline and breaks at the missing March sample. |
| **Selection** | Click **Pin next month** to move the pinned details from one month to the next while focus stays on the button. **Unpin** clears the current pin. |
| **Zoom** | Use **Earlier** and **Later** or Shift+wheel to shift the current view. With chart focus, Shift+Left or Right pans and Shift+Up or Down zooms. Ctrl+wheel zooms around the pointer. **Show all** or Shift+Home restores all six months. |
| **Data** | Click **Replace data** to switch from monthly orders to fractional samples without category labels or a legend. Click **Clear data** to empty the chart, or use **Disable chart** to suspend plot interaction. |

Hover over a category to see its values. Click to pin the details and click the same category again to unpin. Use Tab to focus the chart, Left and Right to move through categories, Home and End to jump to the first and last categories, Enter or Space to toggle the pin, and Escape to dismiss the details.

[C99 source](example.c) · [Chart component guide](../../docs/components.md#charts)

Run these commands from the example's directory.

**Linux**

```sh
sh build.sh
../../build/examples/linux/chart/example_chart
```

**Windows x86**

```powershell
.\build.cmd
..\..\build\examples\x86\chart\example_chart.exe
```

[Dependencies and example catalog](../readme.md#build-and-run)
