// Standalone regression tests for ConvertTool (PR #297 + case/encoding edge cases).
#include "Engine.h"
#include "ConvertTool.h"
#include <cstdio>
#include <cstring>
#include <string>

int vLanguage = 1, vInputType = 0, vFreeMark = 0, vCodeTable = 0, vSwitchKeyStatus = 0,
    vCheckSpelling = 1, vUseModernOrthography = 1, vQuickTelex = 0, vRestoreIfWrongSpelling = 0,
    vFixRecommendBrowser = 1, vUseMacro = 1, vUseMacroInEnglishMode = 1, vAutoCapsMacro = 0,
    vUseSmartSwitchKey = 1, vUpperCaseFirstChar = 0, vTempOffSpelling = 0, vAllowConsonantZFWJ = 0,
    vQuickStartConsonant = 0, vQuickEndConsonant = 0, vRememberCode = 1, vOtherLanguage = 1,
    vTempOffOpenKey = 0;

static int fail = 0;
static int pass = 0;

static void resetConvertFlags() {
    convertToolDontAlertWhenCompleted = false;
    convertToolToAllCaps = false;
    convertToolToAllNonCaps = false;
    convertToolToCapsFirstLetter = false;
    convertToolToCapsEachWord = false;
    convertToolRemoveMark = false;
    convertToolFromCode = 0;
    convertToolToCode = 0;
}

static void check(const char* name, const std::string& got, const std::string& want) {
    if (got == want) {
        pass++;
    } else {
        fail++;
        std::fprintf(stderr, "FAIL convert/%s\n     want [%s]\n     got  [%s]\n",
                     name, want.c_str(), got.c_str());
    }
}

int main() {
    vKeyInit();

    // 1. PR #297: removeMark preserves original case when no case toggle is checked
    resetConvertFlags();
    convertToolRemoveMark = true;
    check("remove-mark-preserve-case", convertUtil("Tiếng Việt Ơi!"), "Tieng Viet Oi!");
    check("remove-mark-preserve-daklak", convertUtil("Đắk Lắk"), "Dak Lak");

    // 2. Keep case & marks unchanged when all options are off
    resetConvertFlags();
    check("noop-preserve-case", convertUtil("Tiếng Việt Ơi!"), "Tiếng Việt Ơi!");

    // 3. removeMark combined with CapsEachWord (including non-ASCII leading char 'ơ')
    resetConvertFlags();
    convertToolRemoveMark = true;
    convertToolToCapsEachWord = true;
    check("remove-mark-caps-each", convertUtil("tiếng việt ơi"), "Tieng Viet Oi");

    // 4. removeMark combined with CapsFirstLetter (capitalizes first letter of each sentence)
    resetConvertFlags();
    convertToolRemoveMark = true;
    convertToolToCapsFirstLetter = true;
    check("remove-mark-caps-first", convertUtil("ơi. tiếng việt"), "Oi. Tieng viet");
    check("remove-mark-caps-first-comma", convertUtil("ơi, tiếng việt"), "Oi, tieng viet");

    // 5. removeMark combined with AllCaps / AllNonCaps
    resetConvertFlags();
    convertToolRemoveMark = true;
    convertToolToAllCaps = true;
    check("remove-mark-all-caps", convertUtil("Tiếng Việt"), "TIENG VIET");

    resetConvertFlags();
    convertToolRemoveMark = true;
    convertToolToAllNonCaps = true;
    check("remove-mark-all-non-caps", convertUtil("TIẾNG VIỆT"), "tieng viet");

    // 6. Round-trip Unicode <-> VNI Windows and Unicode <-> Unicode Compound (incl. last char)
    resetConvertFlags();
    convertToolFromCode = 0;
    convertToolToCode = 2; // VNI Windows
    std::string vniStr = convertUtil("đi cá");
    resetConvertFlags();
    convertToolFromCode = 2;
    convertToolToCode = 0;
    check("roundtrip-vni-last-char", convertUtil(vniStr), "đi cá");

    resetConvertFlags();
    convertToolFromCode = 0;
    convertToolToCode = 3; // Unicode Compound
    std::string compStr = convertUtil("cá");
    check("unicode-to-compound-last-char", compStr, "ca\xCC\x81");
    resetConvertFlags();
    convertToolFromCode = 3;
    convertToolToCode = 0;
    check("roundtrip-compound-last-char", convertUtil(compStr), "cá");

    // 7. TCVN3 (convertToolFromCode = 1) accented vowels must default to lowercase
    resetConvertFlags();
    convertToolFromCode = 0;
    convertToolToCode = 1; // TCVN3
    std::string tcvn3Lower = convertUtil("tiếng việt");
    std::string tcvn3DakLak = convertUtil("Đắk Lắk");
    std::string tcvn3UpperPairs = convertUtil("Ân Ôn Ươ Êm Đêm");
    std::string tcvn3Mixed = convertUtil("ơi tiếng việt");

    resetConvertFlags();
    convertToolFromCode = 1;
    convertToolToCode = 0;
    check("tcvn3-to-unicode-lower", convertUtil(tcvn3Lower), "tiếng việt");
    check("tcvn3-to-unicode-daklak", convertUtil(tcvn3DakLak), "Đắk Lắk");
    check("tcvn3-to-unicode-upper-pairs", convertUtil(tcvn3UpperPairs), "Ân Ôn Ươ Êm Đêm");

    resetConvertFlags();
    convertToolFromCode = 1;
    convertToolToCode = 0;
    convertToolRemoveMark = true;
    check("tcvn3-remove-mark-lower", convertUtil(tcvn3Lower), "tieng viet");
    check("tcvn3-remove-mark-daklak", convertUtil(tcvn3DakLak), "Dak Lak");

    resetConvertFlags();
    convertToolFromCode = 1;
    convertToolToCode = 0;
    convertToolToAllCaps = true;
    check("tcvn3-all-caps", convertUtil(tcvn3Lower), "TIẾNG VIỆT");

    resetConvertFlags();
    convertToolFromCode = 1;
    convertToolToCode = 0;
    convertToolToCapsEachWord = true;
    check("tcvn3-caps-each-word", convertUtil(tcvn3Mixed), "Ơi Tiếng Việt");

    std::printf("convert_tool: pass=%d fail=%d\n", pass, fail);
    return fail == 0 ? 0 : 1;
}
