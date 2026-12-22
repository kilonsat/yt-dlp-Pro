#include <cstdio>
#include "../src/core.h"

static int fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)

int main() {
    const std::string h(64, 'a');
    CHECK(FindHash(h + "  yt-dlp.exe\r", "yt-dlp.exe") == h);
    CHECK(FindHash(h + "  yt-dlp_arm64.exe", "yt-dlp.exe").empty());
    CHECK(FindHash("Hash : " + std::string(64, 'A'), "") == h);
    CHECK(FindHash("abc123", "").empty());

    CHECK(ValidTime(L"") && ValidTime(L"1:02.5"));
    CHECK(!ValidTime(L"1\" --exec"));

    CHECK(Field(L"a\tb\nc") == L"a b c");

    CHECK(FormatArgs(0, 2, 0, false).find(L"height<=720") != std::wstring::npos);
    CHECK(FormatArgs(0, 0, 1, false).find(L"vcodec:h264") != std::wstring::npos);
    CHECK(FormatArgs(1, 1, 0, false).find(L"--audio-format m4a") != std::wstring::npos);
    CHECK(FormatArgs(1, 99, 0, false).find(L"--audio-format mp3") != std::wstring::npos);

    int pct = 0;
    std::string info;
    CHECK(ParseAria("[#1a 5MiB/10MiB(50%) CN:4 DL:1MiB ETA:5s]", pct, info));
    CHECK(pct == 50 && info == "50%  DL:1MiB  ETA:5s");
    CHECK(!ParseAria("[download] 50% of 10MiB", pct, info));

    CHECK(NewerVersion("v2.10", "2.9"));
    CHECK(!NewerVersion("v2.3", "2.3") && !NewerVersion("v2.3.0", "2.3") && !NewerVersion("2.2", "2.3"));
    CHECK(ReleaseTag("{\"tag_name\": \"v2.4\"}") == "v2.4");
    CHECK(ReleaseTag("{\"message\": \"Not Found\"}").empty());

    printf(fails ? "%d test(s) failed\n" : "all tests passed\n", fails);
    return fails != 0;
}
