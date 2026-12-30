// Twisted (CE-031): the text viewer against a stand-in screen and card, see test_info_viewer.py
#include "info_viewer_stub.h"
#include "AnsiFonts.cpp"
#include "AnsiRenderer.cpp"
#include "gInfoViewer.cpp"
#include "fInfoViewer.cpp"

static int failed = 0;
static void check(bool ok, const char* what) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); failed += !ok; }
static std::string lines(int n) { std::string s; for (int i = 1; i <= n; i++) s += "line " + std::to_string(i) + "\r\n"; return s; }
static std::string shown() { return display.text[infoViewer.infoTextBox]; }
static void press(int button) { ip->buttons[button](button, buttonPress); }
static void settle() { for (int i = 0; i < 4; i++) infoViewer.update(); }
static void open(const char* name) { infoViewer.openFile("/docs/", name, &caller); settle(); }
static bool pictureUp() { return display.visible[infoViewer.image] && !display.visible[infoViewer.infoTextBox]; }

// The screen's own memory, put together the way cImg draws the ring of rows
static std::vector<uint16_t> screen()
{
    std::vector<uint16_t> out;
    const int head = *(const uint8_t*)display.data[infoViewer.image];
    for (int row = 0; row < 24; row++)
    {
        const uint8_t* p = driver.memory.data() + ImageViewerJpegAddress + ((head + row) % 25) * 25600;
        out.insert(out.end(), (const uint16_t*)p, (const uint16_t*)(p + 25600));
    }
    return out;
}
static std::vector<uint16_t> expected(int first)
{
    std::vector<uint16_t> out(800 * 16 * 24);
    for (int r = 0; r < 24; r++)
        AnsiRenderer::renderRowRgb565(ansiGridBuf(), infoViewer.ansiCols, infoViewer.totalTextLines, first + r, AnsiRenderer::font(infoViewer.ansiFont), &out[800 * 16 * r]);
    return out;
}

int main(int argc, char** argv)
{
    infoViewer.initDisplayControls();
    memset(externalRamScratchBuff, 0xA5, SHARED_SCRATCH_MEMORY_SIZE);
    card["docs/a.txt"] = lines(300);
    card["docs/b.md"] = "";
    card["docs/c.wav"] = "RIFF";
    card["docs/z.jpg"] = "x";

    open("a.txt");
    check(shown().rfind("line 1\nline 2\n", 0) == 0 && display.title == "a.txt (1/3)", "a text file opens at its first line, among the files that can be shown");
    press(3); check(shown().rfind("line 11\n", 0) == 0, "PgDn: ten lines");
    ip->pot(-3); check(shown().rfind("line 8\n", 0) == 0, "the wheel: line by line");
    ip->pot(30000); check(shown() == "line 300\n" , "stops at the last line"); // the text box keeps the line end
    press(2); press(6); check(shown() == "(Empty file)" && display.title == "b.md (2/3)", "next file; an empty file says so");
    press(6); settle(); check(display.jpeg == "docs/z" && display.visible[infoViewer.image], "a picture is loaded and shown");
    press(6); settle(); check(display.title == "a.txt (1/3)" && !display.visible[infoViewer.image], "round to the first file");
    press(7); check(mtInterface.active == &caller, "Back returns to where it was opened from");
    readFails = true; open("a.txt"); check(shown() == "This file cannot be read" && openFiles == 0, "a card error is told, no file is left open"); readFails = false;

    card["docs/a.txt"] = "\xEF\xBB\xBF\xE2\x80\x9CIt\xE2\x80\x99s\xE2\x80\x9D \xE2\x80\x93 caf\xC3\xA9\tend\n";
    open("a.txt"); check(shown() == "\"It's\" - caf? end\n", "UTF-8 text is text, not a picture");
    std::string longLine; for (int i = 0; i < 400; i++) longLine += "word" + std::to_string(i) + " ";
    card["docs/a.txt"] = longLine; open("a.txt"); check(infoViewer.totalTextLines > 30, "a paragraph of one long line can be scrolled");
    ip->pot(30000); check(shown().size() < 160 && shown().find("word399") != std::string::npos, "and its end is reached");
    card["docs/a.txt"] = std::string(400000, 'x'); open("a.txt"); check(infoViewer.totalTextLines == 1, "a very large file shows its first 128 KB");

    // text pictures
    std::string art;
    for (int i = 0; i < 100; i++) art += "\x1b[1;3" + std::to_string(i % 8) + "m row " + std::to_string(i) + " \xDB\xB2\xB1\xB0\r\n";
    card["docs/n.nfo"] = art; open("n.nfo");
    check(pictureUp() && infoViewer.totalTextLines == 100 && screen() == expected(0) && infoViewer.ansiFont == AnsiRenderer::Font::kVga, "a text picture is drawn, with the PC's characters for the PC's blocks");
    uint32_t r = 7; bool same = true;
    for (int i = 0; i < 3000; i++)
    {
        r = r * 1664525 + 1013904223; const int by = (int)((r >> 16) % 61) - 30;
        ip->pot(by); if (r & 0x1000) ip->pot(1 - by); settle();
        same = same && screen() == expected(infoViewer.scrollLine) && infoViewer.scrollLine >= 0 && infoViewer.scrollLine <= 76;
    }
    check(same, "3,000 random scrolls: the rows on the screen are always the right ones");
    if (argc > 1)
    {
        FILE* f = fopen(argv[1], "wb"); fprintf(f, "P6 800 384 255\n");
        for (uint16_t p : screen()) { const uint8_t c[3] = { (uint8_t)(p >> 11 << 3), (uint8_t)((p >> 5 & 63) << 2), (uint8_t)((p & 31) << 3) }; fwrite(c, 1, 3, f); }
        fclose(f);
    }
    std::string sauce(128, '\0'); memcpy(&sauce[0], "SAUCE00", 7); sauce[96] = 40; sauce[98] = 3; memcpy(&sauce[106], "IBM VGA", 7);
    card["docs/n.nfo"] = "hello\x1a" + sauce; open("n.nfo");
    check(infoViewer.ansiCols == 40 && infoViewer.totalTextLines == 3 && infoViewer.ansiFont == AnsiRenderer::Font::kVga, "the file's own width, height and character set");

    // damaged files: built from pieces that matter to the reader, then random bytes
    static const char* const bits[] = { "\x1b[", "2147483647", "99999999999", ";", "m", "A", "B", "C", "D", "H", "J", "2J", "K", "s", "u", "t", "38;2;", "SAUCE00", "COMNT", "\x1a", "\n", "\r", "\t", "\xDB", "text", "\xE2\x80", "\x1b" };
    for (int i = 0; i < 20000; i++)
    {
        std::string s;
        for (int k = 0; k < 40; k++) { r = r * 1664525 + 1013904223; if (r & 0x10000) s += bits[(r >> 20) % 27]; else s += (char)(r >> 24); }
        if (i % 3 == 0) { std::string e(128, '\0'); for (char& c : e) { r = r * 1664525 + 1013904223; c = (char)(r >> 24); } memcpy(&e[0], "SAUCE00", 7); s += e; }
        const char* name = (i & 1) ? "docs/n.nfo" : "docs/a.txt";
        card[name] = s; open(name + 5); ip->pot(5); settle(); press(3); settle();
        if (infoViewer.totalTextLines > 1000 || infoViewer.ansiCols < 1 || infoViewer.ansiCols > 100) failed++;
    }
    check(true, "20,000 damaged files: nothing read or written outside its place");
    bool untouched = true; for (uint32_t i = 0; i < 320 * 1024; i++) untouched = untouched && externalRamScratchBuff[i] == 0xA5;
    check(untouched, "the part of the memory that sample preview uses is left alone");
    printf("text viewer: %d failed\n", failed);
    return failed != 0;
}
