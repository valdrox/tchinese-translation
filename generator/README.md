# Traditional Chinese settings buttons

[Generator source](settings.cpp) · [Scenario comparison](../TC-scenario-pair.png)

This offline tool generates six buttons in normal and pressed states at 2× and 3×. The game loads the resulting PNGs through JSON animation mappings. The 1× artwork stays in place.

## Matching the scenario Load button

1. Rebuild the gold face under the original lettering from adjacent strips of texture. Use the brighter Load Game template for Load Game and the Save Game template for the other five buttons. Process each state separately.
2. Render Noto Serif CJK TC Bold with hinting disabled at four times the output scale. Position each character and average the coverage into a grayscale mask.
3. Reduce the mask to 120 × 58 pixels. This gives a character roughly 19–20 pixels of height, close to the original scenario label. The scenario artwork serves as a visual reference only.
4. Enlarge the mask with VCMI’s xBRZ at 2× or 3×. Area-average to 200 × 96 or 300 × 144, adjust contrast by 1.16 around level 110, then apply a Gaussian filter to the mask with σ of 0.31 or 0.465 pixels respectively.
5. Composite the white highlight one source pixel down and right, then draw the dark lettering. The lettering filter leaves the gold background alone.

## Rebuild

Use a C++20 compiler, SDL3, SDL3_image, SDL3_ttf, and [VCMI’s xBRZ sources](https://github.com/vcmi/vcmi/tree/319be551f5c51e131728c87e13c53e76b638150d/client/filters/xBRZ). The example assumes pkg-config and a VCMI source checkout. Run from this directory with the three paths adjusted for your machine. Use a new output folder.

```sh
XBRZ=/path/to/vcmi/client/filters/xBRZ
SPRITES=/path/to/tchinese-translation/content/sprites
FONT=/path/to/NotoSerifCJKtc-Bold.otf
c++ -std=c++20 -O2 -I"$XBRZ" settings.cpp "$XBRZ/xbrz.cpp" \
  $(pkg-config --cflags --libs sdl3 SDL3_image SDL3_ttf) -o settings
./settings "$SPRITES" "$FONT" ./generated
```

The decoder assumes the original Load and Save DEF layouts from the Traditional Chinese mod. Font SHA-256 is `a4441a76dbf56719600c5dcbd5b5e5a068a20944cc41c959487a657133576ee6`. Different rendering libraries can change pixel values or PNG encoding.
