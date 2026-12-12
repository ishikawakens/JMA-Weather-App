#include <pebble.h>
#include <ctype.h>

// JMA Weather App (Flint / Pebble 2 Duo)
// Card-style daily view of the official JMA forecast (GPS nearest point):
// header with the point name, a large weather icon and word, the 6-hour
// precipitation probabilities and the min/max temperature.
// UP / DOWN buttons switch the day; SELECT refreshes.

#define NUM_DAYS 7

static Window *s_window;
static Window *s_detail_window;
static MenuLayer *s_menu_layer;
static bool s_detail_open = false;
static bool s_draw_highlight = false;
static Layer *s_lines_layer;
static TextLayer *s_header_layer;
static Layer *s_icon_layer;
static TextLayer *s_word_layer;
static Layer *s_values_layer;
static int s_day = 0;

static char s_word_jp[NUM_DAYS][48];
static char s_word_en[NUM_DAYS][80];
static char s_pop_text[40];
static char s_temp_text[32];
static char s_footer_text[40];
static bool s_loaded[NUM_DAYS];
static int s_code[NUM_DAYS];
static int s_cat2[NUM_DAYS];
static int s_pop[NUM_DAYS];
static int s_min[NUM_DAYS];
static int s_max[NUM_DAYS];

static bool s_detail_loaded[2];
static int s_blocks[2][4];
static char s_wind[2][8];
static char s_locstr[28] = "";
static char s_loc_jp[24] = "";
static char s_areastr[44] = "";
static char s_areastr_jp[44] = "";
static int s_lang = 0; // 0 = English, 1 = Japanese
static int s_invert = 0; // 0 = black on white, 1 = white on black
static GColor fg_color(void) { return (s_invert ^ (s_draw_highlight ? 1 : 0)) ? GColorWhite : GColorBlack; }
static GColor bg_color(void) { return (s_invert ^ (s_draw_highlight ? 1 : 0)) ? GColorBlack : GColorWhite; }
static GFont s_font_jp14;
static GFont s_font_jp18;
static GFont s_font_jp24;
static GFont s_font_num16;
static GFont s_font_num18;
static GFont s_font_num20;
static GFont s_font_num24;

// Main weather category for a JMA code: 1 sun, 2 cloud, 3 rain,
// 4 snow. The "snow or rain" codes 340/361/371 sit in the 300s
// (the rain family) even though their telop starts with snow, so
// they are treated as snow here; everything else follows the
// code's hundreds digit.
static int main_cat(int code) {
  if (code == 340 || code == 361 || code == 371) return 4;
  return code / 100;
}

// Short card-style word for a JMA weather code, e.g. 101 -> "SUN/CLD".
static const char *weather_word(int code) {
  switch (code) {
    case 100: case 130: case 131: return "SUN";
    case 101: case 110: case 111: case 132: return "SUN/CLD";
    case 102: case 103: case 112: case 113: case 114: case 120: case 121:
    case 122: case 125: case 126: case 127: case 128: case 140:
      return "SUN/RN";
    case 104: case 105: case 115: case 116: case 117: return "SUN/SNW";
    case 200: case 209: case 231: return "CLD";
    case 201: case 210: case 211: case 223: return "CLD/SUN";
    case 202: case 203: case 212: case 213: case 214: case 220: case 221:
    case 222: case 224: case 225: case 226: case 230: case 240:
      return "CLD/RN";
    case 204: case 205: case 215: case 216: case 217: case 227: case 228:
    case 229: case 250: return "CLD/SNW";
    case 300: case 302: case 305: case 306: case 307: case 308: case 328:
    case 350: return "RAIN";
    case 301: return "RN/SUN";
    case 303: case 304: case 309: case 314: case 315: case 316: case 317:
    case 318: case 322: case 326: case 327: case 329: case 340:
      return "RN/SNW";
    case 311: return "RN/SUN";
    case 313: case 320: case 321: case 323: case 324: case 325:
      return "RN/CLD";
    case 400: case 405: case 406: case 407: case 425: case 450:
      return "SNOW";
    case 401: case 411: return "SNW/SUN";
    case 402: return "SNOW";
    case 403: case 409: case 414: case 422: case 423: return "SNW/RN";
    case 413: case 420: case 421: return "SNW/CLD";
    default: break;
  }
  if (code < 0) return "--";
  switch (main_cat(code)) {
    case 1: return "SUN";
    case 2: return "CLD";
    case 3: return "RAIN";
    case 4: return "SNOW";
    default: return "--";
  }
}

// Japanese counterpart of weather_word(), e.g. 101 -> "晴れ/曇り".
static const char *weather_word_ja(int code) {
  switch (code) {
    case 100: case 130: case 131: return "晴れ";
    case 101: case 110: case 111: case 132: return "晴れ/曇り";
    case 102: case 103: case 112: case 113: case 114: case 120: case 121:
    case 122: case 125: case 126: case 127: case 128: case 140:
      return "晴れ/雨";
    case 104: case 105: case 115: case 116: case 117: return "晴れ/雪";
    case 200: case 209: case 231: return "曇り";
    case 201: case 210: case 211: case 223: return "曇り/晴れ";
    case 202: case 203: case 212: case 213: case 214: case 220: case 221:
    case 222: case 224: case 225: case 226: case 230: case 240:
      return "曇り/雨";
    case 204: case 205: case 215: case 216: case 217: case 227: case 228:
    case 229: case 250: return "曇り/雪";
    case 300: case 302: case 305: case 306: case 307: case 308: case 328:
    case 350: return "雨";
    case 301: case 311: return "雨/晴れ";
    case 303: case 304: case 309: case 314: case 315: case 316: case 317:
    case 318: case 322: case 326: case 327: case 329: case 340:
      return "雨/雪";
    case 313: case 320: case 321: case 323: case 324: case 325:
      return "雨/曇り";
    case 400: case 402: case 405: case 406: case 407: case 425: case 450:
      return "雪";
    case 401: case 411: return "雪/晴れ";
    case 403: case 409: case 414: case 422: case 423: return "雪/雨";
    case 413: case 420: case 421: return "雪/曇り";
    default: break;
  }
  if (code < 0) return "--";
  switch (main_cat(code)) {
    case 1: return "晴れ";
    case 2: return "曇り";
    case 3: return "雨";
    case 4: return "雪";
    default: return "--";
  }
}

static void draw_cloud(GContext *ctx, int cx, int cy, int s) {
  graphics_fill_circle(ctx, GPoint(cx - 12 * s / 10, cy + 2 * s / 10), 9 * s / 10);
  graphics_fill_circle(ctx, GPoint(cx + 1 * s / 10, cy - 3 * s / 10), 12 * s / 10);
  graphics_fill_circle(ctx, GPoint(cx + 13 * s / 10, cy + 2 * s / 10), 9 * s / 10);
  graphics_fill_rect(ctx, GRect(cx - 12 * s / 10, cy + 2 * s / 10,
                                34 * s / 10, 8 * s / 10), 0, GCornerNone);
}

// Umbrella mark for rain (TV weather-mark style). (cx, cy) is the
// canopy centre; r is the canopy radius.
static void draw_umbrella(GContext *ctx, int cx, int cy, int r) {
  graphics_context_set_fill_color(ctx, fg_color());
  graphics_context_set_stroke_color(ctx, fg_color());
  for (int dy = -r; dy <= 0; dy++) {
    int hw = 0;
    while ((hw + 1) * (hw + 1) + dy * dy <= r * r) hw++;
    graphics_fill_rect(ctx, GRect(cx - hw, cy + dy, hw * 2 + 1, 1), 0, GCornerNone);
  }
  graphics_draw_line(ctx, GPoint(cx, cy - r), GPoint(cx, cy - r - 3));
  graphics_draw_line(ctx, GPoint(cx, cy), GPoint(cx, cy + r));
  graphics_draw_line(ctx, GPoint(cx, cy + r),
                     GPoint(cx - r / 3, cy + r));
  graphics_draw_line(ctx, GPoint(cx - r / 3, cy + r),
                     GPoint(cx - r / 3, cy + r * 3 / 4));
}



// Snowflake mark in the style of the JMA weather symbols: six arms
// with two pairs of branches each.
static void draw_snowflake(GContext *ctx, int cx, int cy, int r) {
  graphics_context_set_stroke_color(ctx, fg_color());
  graphics_context_set_stroke_width(ctx, r >= 12 ? 2 : 1);
  int ux[6] = {0, 87, 87, 0, -87, -87};
  int uy[6] = {-100, -50, 50, 100, 50, -50};
  for (int i = 0; i < 6; i++) {
    int ex = cx + ux[i] * r / 100, ey = cy + uy[i] * r / 100;
    graphics_draw_line(ctx, GPoint(cx, cy), GPoint(ex, ey));
    int ts[2] = {52, 78};
    for (int k = 0; k < 2; k++) {
      int bx = cx + ux[i] * r * ts[k] / 10000;
      int by = cy + uy[i] * r * ts[k] / 10000;
      int bl = r * (k == 0 ? 30 : 20) / 100;
      int px = -uy[i], py = ux[i];
      graphics_draw_line(ctx, GPoint(bx, by),
        GPoint(bx + (ux[i] * 82 + px * 57) * bl / 10000,
               by + (uy[i] * 82 + py * 57) * bl / 10000));
      graphics_draw_line(ctx, GPoint(bx, by),
        GPoint(bx + (ux[i] * 82 - px * 57) * bl / 10000,
               by + (uy[i] * 82 - py * 57) * bl / 10000));
    }
  }
  // Small hollow centre like the symbol chart's flake.
  int cr = r / 6 > 1 ? r / 6 : 1;
  graphics_context_set_fill_color(ctx, bg_color());
  graphics_fill_circle(ctx, GPoint(cx, cy), cr);
  graphics_draw_circle(ctx, GPoint(cx, cy), cr);
}

// Weather icon at (cx, cy); s is the size in tenths (10 = full size).
static void draw_app_icon(GContext *ctx, int cx, int cy, int cat, int s) {
  // draw_snowflake leaves the fill colour at the background colour
  // (its hollow centre), which would make a following cloud/sun icon
  // in a "nochi" pair invisible; reset both colours on entry.
  graphics_context_set_fill_color(ctx, fg_color());
  graphics_context_set_stroke_color(ctx, fg_color());
  switch (cat) {
    case 1: { // sun
      graphics_fill_circle(ctx, GPoint(cx, cy), 10 * s / 10);
      for (int i = 0; i < 8; i++) {
        int dx = 0, dy = 0;
        if (i == 0) { dx = 0; dy = -1; } else if (i == 1) { dx = 1; dy = -1; }
        else if (i == 2) { dx = 1; dy = 0; } else if (i == 3) { dx = 1; dy = 1; }
        else if (i == 4) { dx = 0; dy = 1; } else if (i == 5) { dx = -1; dy = 1; }
        else if (i == 6) { dx = -1; dy = 0; } else { dx = -1; dy = -1; }
        int reach = (dx != 0 && dy != 0) ? 18 * s / 10 : 20 * s / 10;
        graphics_draw_line(ctx,
          GPoint(cx + dx * 14 * s / 10, cy + dy * 14 * s / 10),
          GPoint(cx + dx * reach, cy + dy * reach));
      }
      break;
    }
    case 2: // cloudy
      draw_cloud(ctx, cx, cy, 10 * s / 10);
      break;
    case 3: // rain: umbrella
      draw_umbrella(ctx, cx, cy - 3 * s / 10, 18 * s / 10);
      break;
    case 4: // snow: snowman
      draw_snowflake(ctx, cx, cy, 19 * s / 10);
      break;
    default: // no data yet
      draw_cloud(ctx, cx, cy, 10 * s / 10);
      break;
  }
}




// Secondary-weather badge, drawn at the lower right of the main icon
// so a combined forecast (tokidoki / ichiji) reads as one weather
// mark - the same handling as the watchface. s is in tenths
// (10 = the watchface's badge size).
static void draw_app_badge(GContext *ctx, int cx, int cy, int cat, int s) {
  graphics_context_set_fill_color(ctx, fg_color());
  graphics_context_set_stroke_color(ctx, fg_color());
  graphics_context_set_stroke_width(ctx, 1);
  switch (cat) {
    case 1: // sun
      graphics_fill_circle(ctx, GPoint(cx, cy), 4 * s / 10);
      for (int i = 0; i < 8; i++) {
        int dx = 0, dy = 0;
        if (i == 0) { dx = 0; dy = -1; } else if (i == 1) { dx = 1; dy = -1; }
        else if (i == 2) { dx = 1; dy = 0; } else if (i == 3) { dx = 1; dy = 1; }
        else if (i == 4) { dx = 0; dy = 1; } else if (i == 5) { dx = -1; dy = 1; }
        else if (i == 6) { dx = -1; dy = 0; } else { dx = -1; dy = -1; }
        graphics_draw_line(ctx, GPoint(cx + dx * 6 * s / 10, cy + dy * 6 * s / 10),
                           GPoint(cx + dx * 8 * s / 10, cy + dy * 8 * s / 10));
      }
      break;
    case 2: // cloud
      graphics_fill_circle(ctx, GPoint(cx - 6 * s / 10, cy + 1), 3 * s / 10);
      graphics_fill_circle(ctx, GPoint(cx, cy - 2 * s / 10), 5 * s / 10);
      graphics_fill_circle(ctx, GPoint(cx + 6 * s / 10, cy + 1), 3 * s / 10);
      graphics_fill_rect(ctx, GRect(cx - 6 * s / 10, cy + 1, 13 * s / 10, 4 * s / 10), 0, GCornerNone);
      break;
    case 3: // rain: small umbrella
      draw_umbrella(ctx, cx, cy - 1, 8 * s / 10);
      break;
    case 4: // snow: small snowflake
      draw_snowflake(ctx, cx, cy, 9 * s / 10);
      break;
    default:
      break;
  }
}

// Tiny badge for list rows: the watchface's mini badge.
static void draw_row_badge(GContext *ctx, int cx, int cy, int cat) {
  graphics_context_set_fill_color(ctx, fg_color());
  graphics_context_set_stroke_color(ctx, fg_color());
  graphics_context_set_stroke_width(ctx, 1);
  switch (cat) {
    case 1: // sun
      graphics_fill_circle(ctx, GPoint(cx, cy), 3);
      graphics_draw_line(ctx, GPoint(cx, cy - 5), GPoint(cx, cy - 4));
      graphics_draw_line(ctx, GPoint(cx, cy + 4), GPoint(cx, cy + 5));
      graphics_draw_line(ctx, GPoint(cx - 5, cy), GPoint(cx - 4, cy));
      graphics_draw_line(ctx, GPoint(cx + 4, cy), GPoint(cx + 5, cy));
      graphics_draw_line(ctx, GPoint(cx - 4, cy - 4), GPoint(cx - 3, cy - 3));
      graphics_draw_line(ctx, GPoint(cx + 3, cy - 3), GPoint(cx + 4, cy - 4));
      graphics_draw_line(ctx, GPoint(cx - 4, cy + 4), GPoint(cx - 3, cy + 3));
      graphics_draw_line(ctx, GPoint(cx + 3, cy + 3), GPoint(cx + 4, cy + 4));
      break;
    case 2: // cloud
      graphics_fill_circle(ctx, GPoint(cx - 4, cy + 1), 2);
      graphics_fill_circle(ctx, GPoint(cx, cy - 2), 3);
      graphics_fill_circle(ctx, GPoint(cx + 4, cy + 1), 2);
      graphics_fill_rect(ctx, GRect(cx - 4, cy + 1, 9, 3), 0, GCornerNone);
      break;
    case 3: // rain: tiny umbrella
      draw_umbrella(ctx, cx, cy - 1, 5);
      break;
    case 4: // snow: tiny snowflake
      draw_snowflake(ctx, cx, cy, 5);
      break;
    default:
      break;
  }
}

static void icon_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  int cx = bounds.size.w / 2;
  int cy = bounds.size.h / 2;
  graphics_context_set_fill_color(ctx, fg_color());
  graphics_context_set_stroke_color(ctx, fg_color());

  int code = s_loaded[s_day] ? s_code[s_day] : -1;
  int cat = (code < 0) ? -1 : main_cat(code);
  int raw2 = s_loaded[s_day] ? s_cat2[s_day] : -1;
  int cat2 = (raw2 > 0) ? raw2 / 2 : -1;
  int nochi = (raw2 > 0) && (raw2 % 2) == 1;
  if (cat >= 1 && cat2 >= 1 && cat2 != cat && nochi) {
    // "Nochi": two icons separated by a "/" (the classic JMA notation).
    graphics_context_set_stroke_width(ctx, 2);
    draw_app_icon(ctx, cx - 28, cy - 4, cat, 7);
    draw_app_icon(ctx, cx + 28, cy + 4, cat2, 7);
    graphics_context_set_stroke_width(ctx, 3);
    graphics_draw_line(ctx, GPoint(cx - 5, cy + 12), GPoint(cx + 5, cy - 12));
  } else if (cat >= 1 && cat2 >= 1 && cat2 != cat) {
    // "Tokidoki / ichiji": one combined weather mark, main weather
    // larger, the secondary smaller at its lower right.
    graphics_context_set_stroke_width(ctx, 2);
    draw_app_icon(ctx, cx - 10, cy - 2, cat, 8);
    // The badge sits 4px higher than before: at cy+9 the rain
    // badge's handle and the snow badge's bottom reached the
    // word line below.
    draw_app_badge(ctx, cx + 24, cy + 5, cat2, 15);
  } else {
    graphics_context_set_stroke_width(ctx, 3);
    // The sun is the tallest icon (about 39px vs 35 for the
    // umbrella and snowflake, 25 for the cloud) and its bottom ray
    // crowds the word below; nudge it up 2px - its top has room.
    draw_app_icon(ctx, cx, cy - (cat == 1 ? 2 : 0), cat, 9);
  }
}

static void lines_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  graphics_context_set_stroke_color(ctx, fg_color());
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(6, (bounds.size.h - 168) / 2 + 20), GPoint(bounds.size.w - 6, (bounds.size.h - 168) / 2 + 20));
  graphics_draw_line(ctx, GPoint(6, (bounds.size.h - 168) / 2 + 90), GPoint(bounds.size.w - 6, (bounds.size.h - 168) / 2 + 90));
}

static void format_date(int idx, char *buf, size_t size) {
  time_t t = time(NULL) + (time_t)idx * 24 * 60 * 60;
  struct tm *tm_info = localtime(&t);
  strftime(buf, size, "%m/%d %a", tm_info);
}

static int utf8_chars(const char *s) {
  int n = 0;
  for (int i = 0; s[i]; i++) if ((s[i] & 0xC0) != 0x80) n++;
  return n;
}

// Specific Japanese phrase for a day, or NULL to use the short word.
static const char *phrase_jp(int idx) {
  return s_word_jp[idx][0] ? s_word_jp[idx] : NULL;
}

// Draw one line mixing the JP font (non-ASCII runs) and a system font
// (ASCII runs), centred as a unit. The JP font's half-width glyphs are
// small, so digits and Latin letters use the system font instead.
static int measure_runs(const char *text, GFont jp_font, GFont en_font, int h,
                        char (*runs)[48], GFont *fonts, int *widths) {
  int nruns = 0, total = 0, i = 0;
  while (text[i] && nruns < 16) {
    int ascii = ((unsigned char)text[i] < 0x80) ? 1 : 0;
    int j = i;
    while (text[j] && ((((unsigned char)text[j] < 0x80) ? 1 : 0) == ascii)) j++;
    int len = j - i;
    if (len > 47) len = 47;
    memcpy(runs[nruns], text + i, len);
    runs[nruns][len] = '\0';
    fonts[nruns] = ascii ? en_font : jp_font;
    GSize sz = graphics_text_layout_get_content_size(
        runs[nruns], fonts[nruns], GRect(0, 0, 1000, h),
        GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
    widths[nruns] = sz.w;
    total += sz.w;
    nruns++;
    i = j;
  }
  (void)nruns;
  return total;
}

static void draw_mixed_line_aligned(GContext *ctx, const char *text, int y, int h,
                            GFont jp_font, GFont en_font, GFont en_font_small, int width, bool align_left, int lift_big, int lift_small);

static void draw_mixed_line(GContext *ctx, const char *text, int y, int h,
                            GFont jp_font, GFont en_font, GFont en_font_small, int width) {
  draw_mixed_line_aligned(ctx, text, y, h, jp_font, en_font, en_font_small, width, false, -3, -3);
}

static void draw_mixed_line_aligned(GContext *ctx, const char *text, int y, int h,
                            GFont jp_font, GFont en_font, GFont en_font_small, int width, bool align_left, int lift_big, int lift_small) {
  static char runs[16][48];
  static GFont fonts[16];
  static int widths[16];
  int total = measure_runs(text, jp_font, en_font, h, runs, fonts, widths);
  GFont use_en = en_font;
  if (total > width && en_font_small) {
    total = measure_runs(text, jp_font, en_font_small, h, runs, fonts, widths);
    use_en = en_font_small;
  }
  // Compact stage for the longest strings (e.g. all four blocks at
  // 100%): smaller JP label, 14pt ASCII, no ": " after the label,
  // tighter left margin; drop the trailing % only if still too wide.
  const char *draw_text = text;
  static char compact[64];
  int left_margin = 6;
  // Before shrinking the font, shrink the left margin: strings that
  // fit the screen at the current size keep the bigger font.
  if (align_left && total > width - 6 && total <= width - 2) left_margin = 2;
  GFont compact_en = s_font_num16;
  // Middle stage: shrink only the JP label, keep the ASCII at the
  // bigger size (the same pattern as the watchface POP line).
  if (align_left && total > width - left_margin && jp_font != s_font_jp14 && en_font_small) {
    int t2 = measure_runs(text, s_font_jp14, en_font_small, h, runs, fonts, widths);
    if (t2 <= width - 2) {
      total = t2;
      left_margin = 2;
    }
  }
  if (align_left && total > width - left_margin && jp_font != s_font_jp14) {
    snprintf(compact, sizeof(compact), "%s", text);
    char *colon = strstr(compact, ": ");
    if (colon) memmove(colon, colon + 2, strlen(colon + 2) + 1);
    total = measure_runs(compact, s_font_jp14, compact_en, h, runs, fonts, widths);
    draw_text = compact;
    left_margin = 2;
    size_t clen = strlen(compact);
    if (total > width - left_margin && clen > 0 && compact[clen - 1] == '%') {
      compact[clen - 1] = '\0';
      total = measure_runs(compact, s_font_jp14, compact_en, h, runs, fonts, widths);
    }
  }
  int nruns = 0;
  for (int i = 0; draw_text[i];) {
    int ascii = ((unsigned char)draw_text[i] < 0x80) ? 1 : 0;
    while (draw_text[i] && ((((unsigned char)draw_text[i] < 0x80) ? 1 : 0) == ascii)) i++;
    if (nruns < 16) nruns++;
  }
  (void)use_en;
  int x = align_left ? left_margin : (width - total) / 2;
  if (x < 0) x = 0;
  for (int r = 0; r < nruns; r++) {
    // The system Gothic fonts sit lower than the JP font in the same
    // box; lift ASCII runs so the baselines line up. The lift depends
    // on the ASCII size: 24pt runs need more than 18/14pt runs.
    int dy = (fonts[r] == jp_font || fonts[r] == s_font_jp14) ? 0
             : (en_font_small && fonts[r] == en_font_small) ? lift_small
             : (fonts[r] == compact_en) ? lift_small
             : lift_big;
    graphics_draw_text(ctx, runs[r], fonts[r], GRect(x, y + dy, widths[r] + 6, h),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    x += widths[r];
  }
}

// Remove the ": " after a label (the last compaction step).
static void strip_label_colon(char *text) {
  char *colon = strstr(text, ": ");
  if (colon) memmove(colon, colon + 2, strlen(colon + 2) + 1);
}

// Draw one detail line at a given size tier (label font + number
// font), runs split the same way as measure_runs.
static void draw_line_at_tier(GContext *ctx, const char *text, int y,
                              GFont jp_font, GFont en_font) {
  static char runs[16][48];
  static GFont fonts[16];
  static int widths[16];
  measure_runs(text, jp_font, en_font, 26, runs, fonts, widths);
  int nruns = 0;
  for (int i = 0; text[i];) {
    int ascii = ((unsigned char)text[i] < 0x80) ? 1 : 0;
    while (text[i] && (((unsigned char)text[i] < 0x80) ? 1 : 0) == ascii) i++;
    if (nruns < 16) nruns++;
  }
  int x = 6;
  for (int r = 0; r < nruns; r++) {
    // Number runs: the JP glyphs sit 1px lower in their box than
    // the Arial digits at 24px, so -5 (not -6) aligns the bottoms.
    int dy = (fonts[r] == jp_font) ? 0
           : (en_font == s_font_num24) ? -5 : -1;
    graphics_draw_text(ctx, runs[r], fonts[r],
                       GRect(x, y + dy, widths[r] + 6, 26),
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentLeft, NULL);
    x += widths[r];
  }
}

static void values_update_proc(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
  graphics_context_set_text_color(ctx, fg_color());
  // The POP and TEMP lines share one size tier, so the two lines
  // never end up at visibly different sizes: today and tomorrow
  // carry the long 4-block POP string, which used to shrink the
  // POP line alone while TEMP stayed large. Tiers step both
  // lines down together; the last tier also drops ": ".
  static char pop_c[64], temp_c[64];
  GFont tier_jp[5];
  GFont tier_en[5];
  int ntiers, strip_tier;
  if (s_lang == 1) {
    tier_jp[0] = s_font_jp18; tier_en[0] = s_font_num24;
    tier_jp[1] = s_font_jp18; tier_en[1] = s_font_num20;
    tier_jp[2] = s_font_jp14; tier_en[2] = s_font_num20;
    tier_jp[3] = s_font_jp14; tier_en[3] = s_font_num16;
    tier_jp[4] = s_font_jp14; tier_en[4] = s_font_num16;
    ntiers = 5;
    strip_tier = 4;
  } else {
    // English: the short lines of day 3+ stay at 20px (24px was
    // too large), and the long 4-block lines of day 1-2 get an
    // 18px tier so they stay as large as fits.
    tier_jp[0] = s_font_jp14; tier_en[0] = s_font_num20;
    tier_jp[1] = s_font_jp14; tier_en[1] = s_font_num18;
    tier_jp[2] = s_font_jp14; tier_en[2] = s_font_num16;
    tier_jp[3] = s_font_jp14; tier_en[3] = s_font_num16;
    ntiers = 4;
    strip_tier = 3;
  }
  const char *texts[2] = { s_pop_text, s_temp_text };
  int tier = strip_tier;
  for (int t = 0; t < ntiers; t++) {
    if (t == strip_tier) {
      snprintf(pop_c, sizeof(pop_c), "%s", s_pop_text);
      snprintf(temp_c, sizeof(temp_c), "%s", s_temp_text);
      strip_label_colon(pop_c);
      strip_label_colon(temp_c);
      texts[0] = pop_c;
      texts[1] = temp_c;
    }
    static char runs[16][48];
    static GFont fonts[16];
    static int widths[16];
    int w0 = measure_runs(texts[0], tier_jp[t], tier_en[t], 26, runs, fonts, widths);
    int w1 = measure_runs(texts[1], tier_jp[t], tier_en[t], 26, runs, fonts, widths);
    if (w0 <= b.size.w - 4 && w1 <= b.size.w - 4) { tier = t; break; }
  }
  draw_line_at_tier(ctx, texts[0], 3, tier_jp[tier], tier_en[tier]);
  draw_line_at_tier(ctx, texts[1], 31, tier_jp[tier], tier_en[tier]);
  draw_mixed_line(ctx, s_footer_text, 58, 20, s_font_jp18, s_font_num20, s_font_num16, b.size.w);
}

static void update_display(void) {
  if (!s_detail_open) return;
  window_set_background_color(s_detail_window, bg_color());
  text_layer_set_text_color(s_header_layer, fg_color());
  text_layer_set_text_color(s_word_layer, fg_color());
  layer_mark_dirty(s_lines_layer);
  static char header_buf[52];
  static char pop_buf[32];
  static char temp_buf[24];
  static char footer_buf[24];
  int idx = s_day;

  bool ja = (s_lang == 1);

  if (ja) {
    text_layer_set_font(s_header_layer, s_font_jp14);
    snprintf(header_buf, sizeof(header_buf), "%s",
             s_areastr_jp[0] ? s_areastr_jp :
             (s_loc_jp[0] ? s_loc_jp : "現在地"));
  } else {
    text_layer_set_font(s_header_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD));
    if (s_locstr[0]) {
      char up[44];
      snprintf(up, sizeof(up), "%s", s_areastr[0] ? s_areastr : s_locstr);
      for (int i = 0; up[i]; i++) up[i] = toupper((unsigned char)up[i]);
#ifdef PBL_ROUND
      snprintf(header_buf, sizeof(header_buf), "%s", up);
#else
      snprintf(header_buf, sizeof(header_buf), "JMA %s", up);
#endif
    } else {
      snprintf(header_buf, sizeof(header_buf), "JMA WEATHER");
    }
  }
  text_layer_set_text(s_header_layer, header_buf);

  if (!s_loaded[idx]) {
    text_layer_set_font(s_word_layer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
    text_layer_set_text(s_word_layer, "--");
    snprintf(s_pop_text, sizeof(s_pop_text), "%s", ja ? "降水: --" : "POP: --");
    snprintf(s_temp_text, sizeof(s_temp_text), "%s", ja ? "気温: -/-C" : "TEMP: -/-C");
  } else {
    if (ja) {
      const char *ph = phrase_jp(idx);
      if (ph) {
        int n = utf8_chars(ph);
        text_layer_set_font(s_word_layer, n <= 8 ? s_font_jp18 : s_font_jp14);
        text_layer_set_text(s_word_layer, ph);
      } else {
        text_layer_set_font(s_word_layer, s_font_jp18);
        text_layer_set_text(s_word_layer, weather_word_ja(s_code[idx]));
      }
    } else {
      const char *w = s_word_en[idx][0] ? s_word_en[idx] : weather_word(s_code[idx]);
      int n = strlen(w);
      text_layer_set_font(s_word_layer, n <= 10 ? fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD)
                                     : (n <= 15 ? fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD)
                                                : fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD)));
      text_layer_set_text(s_word_layer, w);
    }

    if (idx < 2 && s_detail_loaded[idx]) {
      char b[4][6];
      for (int i = 0; i < 4; i++) {
        if (s_blocks[idx][i] >= 0) snprintf(b[i], sizeof(b[i]), "%d", s_blocks[idx][i]);
        else snprintf(b[i], sizeof(b[i]), "-");
      }
      snprintf(pop_buf, sizeof(pop_buf), ja ? "降水: %s/%s/%s/%s%%" : "POP: %s/%s/%s/%s%%",
               b[0], b[1], b[2], b[3]);
    } else if (s_pop[idx] >= 0) {
      snprintf(pop_buf, sizeof(pop_buf), ja ? "降水: %d%%" : "POP: %d%%", s_pop[idx]);
    } else {
      snprintf(pop_buf, sizeof(pop_buf), ja ? "降水: --%%" : "POP: --%%");
    }
    snprintf(s_pop_text, sizeof(s_pop_text), "%s", pop_buf);

    if (s_min[idx] > -999 && s_max[idx] > -999) {
      snprintf(temp_buf, sizeof(temp_buf), ja ? "気温: %d/%dC" : "TEMP: %d/%dC", s_min[idx], s_max[idx]);
    } else if (s_max[idx] > -999) {
      snprintf(temp_buf, sizeof(temp_buf), ja ? "気温: -/%dC" : "TEMP: -/%dC", s_max[idx]);
    } else {
      snprintf(temp_buf, sizeof(temp_buf), ja ? "気温: -/-C" : "TEMP: -/-C");
    }
    snprintf(s_temp_text, sizeof(s_temp_text), "%s", temp_buf);
  }

  if (ja) {
    static const char *WDAY_JA[7] = {"日", "月", "火", "水", "木", "金", "土"};
    time_t t = time(NULL) + (time_t)idx * 24 * 60 * 60;
    struct tm *tm_info = localtime(&t);
    snprintf(footer_buf, sizeof(footer_buf), "%d月%d日(%s) (%d/7)",
             tm_info->tm_mon + 1, tm_info->tm_mday, WDAY_JA[tm_info->tm_wday], idx + 1);
  } else {
    char date_buf[16];
    format_date(idx, date_buf, sizeof(date_buf));
    snprintf(footer_buf, sizeof(footer_buf), "%s  (%d/7)", date_buf, idx + 1);
  }
  snprintf(s_footer_text, sizeof(s_footer_text), "%s", footer_buf);

  layer_mark_dirty(s_icon_layer);
  layer_mark_dirty(s_values_layer);
}

static void refresh_list(void) {
  if (s_menu_layer) menu_layer_reload_data(s_menu_layer);
}

static void request_weather(void) {
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) != APP_MSG_OK) return;
  dict_write_int(iter, MESSAGE_KEY_REQUEST, &(int){1}, sizeof(int), true);
  app_message_outbox_send();
}

// Manual refresh: the phone side must bypass its edition cache.
static void request_weather_force(void) {
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) != APP_MSG_OK) return;
  dict_write_int(iter, MESSAGE_KEY_REQUEST, &(int){1}, sizeof(int), true);
  dict_write_int(iter, MESSAGE_KEY_FORCE, &(int){1}, sizeof(int), true);
  app_message_outbox_send();
}

static void inbox_received_handler(DictionaryIterator *iter, void *context) {
  Tuple *type_t = dict_find(iter, MESSAGE_KEY_TYPE);
  if (!type_t) return;
  int type = type_t->value->int32;
  Tuple *t;

  if (type == 2) {
    if ((t = dict_find(iter, MESSAGE_KEY_LOCSTR))) {
      snprintf(s_locstr, sizeof(s_locstr), "%s", t->value->cstring);
    }
    if ((t = dict_find(iter, MESSAGE_KEY_LOCSTR_JP))) {
      snprintf(s_loc_jp, sizeof(s_loc_jp), "%s", t->value->cstring);
    }
    if ((t = dict_find(iter, MESSAGE_KEY_AREASTR))) {
      snprintf(s_areastr, sizeof(s_areastr), "%s", t->value->cstring);
    }
    if ((t = dict_find(iter, MESSAGE_KEY_AREASTR_JP))) {
      snprintf(s_areastr_jp, sizeof(s_areastr_jp), "%s", t->value->cstring);
    }
    if ((t = dict_find(iter, MESSAGE_KEY_INVERT))) s_invert = t->value->int32;
    if ((t = dict_find(iter, MESSAGE_KEY_LANG))) s_lang = t->value->int32;
    persist_write_int(1, s_lang);
    persist_write_string(2, s_loc_jp);
    persist_write_string(3, s_locstr);
    persist_write_string(4, s_areastr);
    persist_write_string(5, s_areastr_jp);
    persist_write_int(6, s_invert);
    if (s_menu_layer) {
      menu_layer_set_normal_colors(s_menu_layer, bg_color(), fg_color());
      menu_layer_set_highlight_colors(s_menu_layer, fg_color(), bg_color());
    }
    refresh_list();
    update_display();
    return;
  }

  Tuple *idx_t = dict_find(iter, MESSAGE_KEY_IDX);
  if (!idx_t) return;
  int idx = idx_t->value->int32;

  if (type == 0 && idx >= 0 && idx < NUM_DAYS) {
    if ((t = dict_find(iter, MESSAGE_KEY_CODE))) s_code[idx] = t->value->int32;
    if ((t = dict_find(iter, MESSAGE_KEY_CAT2))) s_cat2[idx] = t->value->int32;
    if ((t = dict_find(iter, MESSAGE_KEY_WORD_JP))) {
      snprintf(s_word_jp[idx], sizeof(s_word_jp[idx]), "%s", t->value->cstring);
    }
    if ((t = dict_find(iter, MESSAGE_KEY_WORD_EN))) {
      snprintf(s_word_en[idx], sizeof(s_word_en[idx]), "%s", t->value->cstring);
    }
    if ((t = dict_find(iter, MESSAGE_KEY_POP))) s_pop[idx] = t->value->int32;
    if ((t = dict_find(iter, MESSAGE_KEY_MIN))) s_min[idx] = t->value->int32;
    if ((t = dict_find(iter, MESSAGE_KEY_MAX))) s_max[idx] = t->value->int32;
    s_loaded[idx] = true;
    refresh_list();
    update_display();
  } else if (type == 1 && idx >= 0 && idx < 2) {
    if ((t = dict_find(iter, MESSAGE_KEY_POP0))) s_blocks[idx][0] = t->value->int32;
    if ((t = dict_find(iter, MESSAGE_KEY_POP1))) s_blocks[idx][1] = t->value->int32;
    if ((t = dict_find(iter, MESSAGE_KEY_POP2))) s_blocks[idx][2] = t->value->int32;
    if ((t = dict_find(iter, MESSAGE_KEY_POP3))) s_blocks[idx][3] = t->value->int32;
    if ((t = dict_find(iter, MESSAGE_KEY_WIND))) {
      snprintf(s_wind[idx], sizeof(s_wind[idx]), "%s", t->value->cstring);
    }
    s_detail_loaded[idx] = true;
    refresh_list();
    update_display();
  }
}

// ---------- List (MenuLayer): scroll the 7 days, SELECT opens detail ----------

static uint16_t menu_num_rows(MenuLayer *menu_layer, uint16_t section_index, void *data) {
  return NUM_DAYS;
}

static int16_t menu_cell_height(MenuLayer *menu_layer, MenuIndex *cell_index, void *data) {
  // Today/tomorrow get a fourth line with the four 6-hour POP blocks.
  if (cell_index->row < 2 && s_detail_loaded[cell_index->row]) return 62;
  return 38;
}

static void menu_draw_row(GContext *ctx, const Layer *cell_layer, MenuIndex *cell_index, void *data) {
  int idx = cell_index->row;
  GRect b = layer_get_bounds(cell_layer);
  s_draw_highlight = menu_cell_layer_is_highlighted(cell_layer);
  graphics_context_set_text_color(ctx, fg_color());
  graphics_context_set_fill_color(ctx, fg_color());
  graphics_context_set_stroke_color(ctx, fg_color());
  if (s_loaded[idx]) {
    int cat = main_cat(s_code[idx]);
    int raw2 = s_cat2[idx];
    int cat2 = (raw2 > 0) ? raw2 / 2 : -1;
    bool nochi = (raw2 > 0) && (raw2 % 2) == 1;
    graphics_context_set_stroke_width(ctx, 1);
    int icy = b.size.h / 2;
    if (cat2 >= 1 && cat2 != cat && nochi) {
      draw_app_icon(ctx, 14, icy - 2, cat, 3);
      graphics_context_set_stroke_color(ctx, fg_color());
      graphics_draw_line(ctx, GPoint(24, icy + 4), GPoint(28, icy - 8));
      draw_app_icon(ctx, 36, icy + 2, cat2, 3);
    } else if (cat2 >= 1 && cat2 != cat) {
      draw_app_icon(ctx, 17, icy - 3, cat, 4);
      draw_row_badge(ctx, 33, icy + 2, cat2);
    } else {
      draw_app_icon(ctx, 24, icy, cat, 4);
    }
  }
  char line1[24], line2[24], line3[24];
  bool ja = (s_lang == 1);
  if (ja) {
    static const char *WDAY_JA[7] = {"\u65e5", "\u6708", "\u706b", "\u6c34", "\u6728", "\u91d1", "\u571f"};
    time_t t = time(NULL) + (time_t)idx * 24 * 60 * 60;
    struct tm *ti = localtime(&t);
    snprintf(line1, sizeof(line1), "%d\u6708%d\u65e5(%s)", ti->tm_mon + 1, ti->tm_mday, WDAY_JA[ti->tm_wday]);
  } else {
    format_date(idx, line1, sizeof(line1));
  }
  bool detail_row = (idx < 2 && s_detail_loaded[idx]);
  char line4[24] = "";
  if (s_loaded[idx]) {
    // List rows keep the short word; the full phrase is shown in the
    // detail view only.
    char mn[8], mx[8], pp[8];
    if (s_min[idx] > -999) snprintf(mn, sizeof(mn), "%d", s_min[idx]); else snprintf(mn, sizeof(mn), "-");
    if (s_max[idx] > -999) snprintf(mx, sizeof(mx), "%d", s_max[idx]); else snprintf(mx, sizeof(mx), "-");
    if (detail_row) {
      snprintf(line3, sizeof(line3), "%s/%sC", mn, mx);
      char bb[4][6];
      for (int i = 0; i < 4; i++) {
        if (s_blocks[idx][i] >= 0) snprintf(bb[i], sizeof(bb[i]), "%d", s_blocks[idx][i]);
        else snprintf(bb[i], sizeof(bb[i]), "-");
      }
      snprintf(line4, sizeof(line4), "%s/%s/%s/%s%%", bb[0], bb[1], bb[2], bb[3]);
    } else {
      if (s_pop[idx] >= 0) snprintf(pp, sizeof(pp), "%d%%", s_pop[idx]); else snprintf(pp, sizeof(pp), "--%%");
      snprintf(line3, sizeof(line3), "%s/%sC %s", mn, mx, pp);
    }
  } else {
    snprintf(line3, sizeof(line3), "--");
  }
  GFont f1 = ja ? s_font_jp14 : fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  // Temperatures and precipitation probability are digits only:
  // draw them in Arial Narrow 20 for legibility.
  GFont f2 = s_font_num20;
  GFont f3 = s_font_num20;
  int y0 = detail_row ? 1 : 2;
  {
    // Date line: digits in the narrow numeric font in both
    // languages, other runs in the language font (JP14 / Gothic 14).
    int dx = 48;
    const char *p = line1;
    while (*p) {
      bool digit = (*p >= '0' && *p <= '9');
      char run[24];
      int ri = 0;
      while (*p && (((*p >= '0' && *p <= '9')) == digit) && ri < 23) {
        run[ri++] = *p++;
      }
      run[ri] = '\0';
      GFont rf = digit ? s_font_num16 : f1;
      GSize rs = graphics_text_layout_get_content_size(
          run, rf, GRect(0, 0, 300, 20), GTextOverflowModeFill,
          GTextAlignmentLeft);
      graphics_draw_text(ctx, run, rf,
                         GRect(dx, y0 + (digit ? -1 : 0), rs.w + 4, 18),
                         GTextOverflowModeFill, GTextAlignmentLeft, NULL);
      dx += rs.w;
    }
  }
  {
    // The longest strings (sub-zero two-digit temperatures plus
    // 100%) step down to 16pt so this line is never truncated.
    GSize lw = graphics_text_layout_get_content_size(
        line3, f2, GRect(0, 0, 300, 24), GTextOverflowModeFill,
        GTextAlignmentLeft);
    if (lw.w > b.size.w - 50) f2 = s_font_num16;
  }
  graphics_draw_text(ctx, line3, f2, GRect(48, y0 + 15, b.size.w - 50, 21), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  if (detail_row) {
    // The blocks line runs the full width under the icon: 18pt regular
    // when it fits, stepping down to 14pt regular for the longest
    // strings so nothing is ever truncated.
    GSize bw = graphics_text_layout_get_content_size(
        line4, f3, GRect(0, 0, 300, 24), GTextOverflowModeFill,
        GTextAlignmentLeft);
    if (bw.w > b.size.w - 8) {
      f3 = s_font_num16;
    }
    graphics_draw_text(ctx, line4, f3, GRect(4, y0 + 37, b.size.w - 8, 21), GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
  }
  s_draw_highlight = false;
}

static void menu_select_click(MenuLayer *menu_layer, MenuIndex *cell_index, void *data) {
  s_day = cell_index->row;
  window_stack_push(s_detail_window, true);
}

static void menu_select_long_click(MenuLayer *menu_layer, MenuIndex *cell_index, void *data) {
  request_weather_force();
}

// ---------- Buttons: UP/DOWN switch day, SELECT refreshes ----------

static void up_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_day > 0) { s_day--; update_display(); }
}

static void down_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_day < NUM_DAYS - 1) { s_day++; update_display(); }
}

static void select_click_handler(ClickRecognizerRef recognizer, void *context) {
  request_weather_force();
}

static void click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, up_click_handler);
  window_single_click_subscribe(BUTTON_ID_DOWN, down_click_handler);
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click_handler);
}

// ---------- Window ----------

static void main_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);
  window_set_background_color(window, bg_color());

  s_menu_layer = menu_layer_create(bounds);
  menu_layer_set_callbacks(s_menu_layer, NULL, (MenuLayerCallbacks) {
    .get_num_rows = menu_num_rows,
    .get_cell_height = menu_cell_height,
    .draw_row = menu_draw_row,
    .select_click = menu_select_click,
    .select_long_click = menu_select_long_click,
  });
  menu_layer_set_normal_colors(s_menu_layer, bg_color(), fg_color());
  menu_layer_set_highlight_colors(s_menu_layer, fg_color(), bg_color());
  menu_layer_pad_bottom_enable(s_menu_layer, false);
  menu_layer_set_click_config_onto_window(s_menu_layer, window);
  layer_add_child(window_layer, menu_layer_get_layer(s_menu_layer));
}

static void main_window_unload(Window *window) {
  menu_layer_destroy(s_menu_layer);
  s_menu_layer = NULL;
}

static void window_load(Window *window) {
  s_detail_open = true;
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);
  window_set_background_color(window, bg_color());

  s_lines_layer = layer_create(bounds);
  layer_set_update_proc(s_lines_layer, lines_update_proc);
  layer_add_child(window_layer, s_lines_layer);

  int base = (bounds.size.h - 168) / 2;
  int top_off = PBL_IF_ROUND_ELSE(18, 2);
  s_header_layer = text_layer_create(GRect(0, base + top_off, bounds.size.w, 18));
  text_layer_set_font(s_header_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD));
  text_layer_set_text_alignment(s_header_layer, GTextAlignmentCenter);
  text_layer_set_background_color(s_header_layer, GColorClear);
  layer_add_child(window_layer, text_layer_get_layer(s_header_layer));

  s_icon_layer = layer_create(GRect(0, base + 21, bounds.size.w, 46));
  layer_set_update_proc(s_icon_layer, icon_update_proc);
  layer_add_child(window_layer, s_icon_layer);

  s_word_layer = text_layer_create(GRect(0, base + 62, bounds.size.w, 28));
  text_layer_set_font(s_word_layer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_text_alignment(s_word_layer, GTextAlignmentCenter);
  text_layer_set_background_color(s_word_layer, GColorClear);
  layer_add_child(window_layer, text_layer_get_layer(s_word_layer));

  s_values_layer = layer_create(GRect(0, base + 90, bounds.size.w, 78));
  layer_set_update_proc(s_values_layer, values_update_proc);
  layer_add_child(window_layer, s_values_layer);

  update_display();
}

static void window_unload(Window *window) {
  s_detail_open = false;
  text_layer_destroy(s_header_layer);
  text_layer_destroy(s_word_layer);
  layer_destroy(s_values_layer);
  layer_destroy(s_icon_layer);
  layer_destroy(s_lines_layer);
}

static void init(void) {
  for (int i = 0; i < NUM_DAYS; i++) {
    s_loaded[i] = false;
    s_code[i] = -1; s_pop[i] = -1; s_min[i] = -999; s_max[i] = -999;
  }
  for (int i = 0; i < 2; i++) {
    s_detail_loaded[i] = false;
    s_wind[i][0] = '\0';
    for (int j = 0; j < 4; j++) s_blocks[i][j] = -1;
  }

  s_lang = persist_exists(1) ? persist_read_int(1) : 0;
  if (persist_exists(2)) persist_read_string(2, s_loc_jp, sizeof(s_loc_jp));
  if (persist_exists(3)) persist_read_string(3, s_locstr, sizeof(s_locstr));
  if (persist_exists(4)) persist_read_string(4, s_areastr, sizeof(s_areastr));
  if (persist_exists(5)) persist_read_string(5, s_areastr_jp, sizeof(s_areastr_jp));
  s_invert = persist_exists(6) ? persist_read_int(6) : 0;


  s_font_jp14 = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_JP_BOLD_14));
  s_font_jp18 = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_JP_BOLD_18));
  s_font_jp24 = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_JP_BOLD_24));
  s_font_num16 = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_NUM_16));
  s_font_num18 = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_NUM_18));
  s_font_num20 = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_NUM_20));
  s_font_num24 = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_NUM_24));

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = main_window_load,
    .unload = main_window_unload
  });
  s_detail_window = window_create();
  window_set_click_config_provider(s_detail_window, click_config_provider);
  window_set_window_handlers(s_detail_window, (WindowHandlers) {
    .load = window_load,
    .unload = window_unload
  });
  window_stack_push(s_window, true);






































  app_message_register_inbox_received(inbox_received_handler);
  app_message_open(512, 64);
  update_display();
  request_weather();
}

static void deinit(void) {
  window_destroy(s_detail_window);
  window_destroy(s_window);
  fonts_unload_custom_font(s_font_jp14);
  fonts_unload_custom_font(s_font_jp18);
  fonts_unload_custom_font(s_font_jp24);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
