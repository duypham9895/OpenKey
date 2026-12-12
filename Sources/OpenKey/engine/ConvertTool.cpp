//
//  ConvertTool.cpp
//  OpenKey
//
//  Created by Tuyen on 9/4/19.
//  Copyright © 2019 Tuyen Mai. All rights reserved.
//
#include <locale>
#include <codecvt>
#include "ConvertTool.h"
#include "Engine.h"
#include <iostream>
#include <memory.h>

//option
bool convertToolDontAlertWhenCompleted = false;
bool convertToolToAllCaps = false;
bool convertToolToAllNonCaps = false;
bool convertToolToCapsFirstLetter = false;
bool convertToolToCapsEachWord = false;
bool convertToolRemoveMark = false;
Uint8 convertToolFromCode = 0;
Uint8 convertToolToCode = 0;
int convertToolHotKey = 0;

static vector<Uint8> _breakCode = {'.', '?', '!'};

static bool findKeyCode(const Uint32& charCode, const Uint8& code, int& j, int& k) {
    //find character which has tone/mark
    for (map<Uint32, vector<Uint16>>::iterator it = _codeTable[code].begin(); it != _codeTable[code].end(); ++it) {
        for (int z = 0; z < it->second.size(); z++) {
            if (charCode == it->second[z]) {
                j = it->first;
                k = z;
                return true;
            }//end if
        }
    }
    return false;
}

static Uint16 getUnicodeCompoundMarkIndex(const Uint16& mark) {
    for (int i = 0; i < 5; i++) {
        if (mark == _unicodeCompoundMark[i]) {
            return ((i + 1) << 13);
        }
    }
    return 0;
}

string convertUtil(const string& sourceString) {
    wstring data = utf8ToWideString(sourceString);
    Uint32 sourceCharCode = 0, target = 0;
    int codeTableRow, codeTableCol, extraCharsConsumed;
    vector<wchar_t> _temp;
    bool hasBreak = false;
    bool shouldUpperCase = false;
    if (convertToolToCapsFirstLetter || convertToolToCapsEachWord)
        shouldUpperCase = true;
    if (convertToolToAllNonCaps)
        shouldUpperCase = false;

    for (size_t i = 0; i < data.size(); i++) {
        extraCharsConsumed = 0;
        bool matched = false;

        // Try 2-char sequences first for multi-byte encodings (VNI, CP1258, Unicode Compound)
        if (i + 1 < data.size()) {
            switch (convertToolFromCode) {
                case 2: // VNI
                case 4: // 1258
                    sourceCharCode = (Uint32)(Uint16)data[i] | ((Uint32)(Uint16)data[i + 1] << 8);
                    if (findKeyCode(sourceCharCode, convertToolFromCode, codeTableRow, codeTableCol)) {
                        matched = true;
                        extraCharsConsumed = 1;
                    }
                    break;
                case 3: // Unicode Compound
                    target = getUnicodeCompoundMarkIndex((Uint16)data[i + 1]);
                    if (target > 0) {
                        sourceCharCode = (Uint32)(Uint16)data[i] | target;
                        if (findKeyCode(sourceCharCode, convertToolFromCode, codeTableRow, codeTableCol)) {
                            matched = true;
                            extraCharsConsumed = 1;
                        }
                    }
                    break;
                default:
                    break;
            }
        }

        // Fall back to single character lookup (also covers the last character)
        if (!matched) {
            sourceCharCode = (Uint32)(Uint16)data[i];
            matched = findKeyCode(sourceCharCode, convertToolFromCode, codeTableRow, codeTableCol);
        }

        if (matched) {
            i += extraCharsConsumed;
            // Default case-ambiguous entries (e.g., TCVN3 accented vowels) to lowercase
            if (codeTableCol % 2 == 0) {
                const vector<Uint16>& srcRow = _codeTable[convertToolFromCode][codeTableRow];
                if ((size_t)(codeTableCol + 1) < srcRow.size() && srcRow[codeTableCol] == srcRow[codeTableCol + 1]) {
                    codeTableCol++;
                }
            }
            target = _codeTable[convertToolToCode][codeTableRow][codeTableCol];
            if ((convertToolToAllCaps || shouldUpperCase) && codeTableCol % 2 != 0) {
                target = _codeTable[convertToolToCode][codeTableRow][codeTableCol - 1];
            } else if (convertToolToAllNonCaps && codeTableCol % 2 == 0) {
                target = _codeTable[convertToolToCode][codeTableRow][codeTableCol + 1];
            }

            //remove mark/tone
            if (convertToolRemoveMark) {
                target = keyCodeToCharacter((Uint8)codeTableRow);
                if (convertToolToAllCaps || shouldUpperCase) {
                    target = towupper(target);
                } else if (convertToolToAllNonCaps) {
                    target = towlower(target);
                } else if (codeTableCol % 2 == 0) {
                    target = towupper(target);
                } else {
                    target = towlower(target);
                }
            }

            if (convertToolToCode == 0 || convertToolToCode == 1) { //Unicode
                _temp.push_back((wchar_t)target);
            } else if (convertToolToCode == 2 || convertToolToCode == 4) { //VNI, VN Locale 1258
                if (HIBYTE(target) > 32) {
                    _temp.push_back((wchar_t)(Uint8)target);
                    _temp.push_back((wchar_t)(target >> 8));
                } else {
                    _temp.push_back((wchar_t)(Uint8)target);
                }
            } else if (convertToolToCode == 3) { //Unicode Compound
                if ((target >> 13) > 0) {
                    _temp.push_back((wchar_t)(target & 0x1FFF));
                    _temp.push_back((wchar_t)_unicodeCompoundMark[(target >> 13) - 1]);
                } else {
                    _temp.push_back((wchar_t)target);
                }
            }
            shouldUpperCase = false;
            hasBreak = false;
            continue;
        }

        //if dont find => normal char
        if (convertToolToAllCaps || shouldUpperCase)
            _temp.push_back(towupper(data[i]));
        else if (convertToolToAllNonCaps)
            _temp.push_back(towlower(data[i]));
        else
            _temp.push_back(data[i]);

        if (sourceCharCode == '\n' || (hasBreak && sourceCharCode == ' ')) {
            if (convertToolToCapsFirstLetter || convertToolToCapsEachWord)
                shouldUpperCase = true;
        } else if (sourceCharCode == ' ' && convertToolToCapsEachWord) {
            shouldUpperCase = true;
        } else if (std::find(_breakCode.begin(), _breakCode.end(), sourceCharCode) != _breakCode.end()) {
            hasBreak = true;
        } else {
            shouldUpperCase = false;
            hasBreak = false;
        }
    }
    _temp.push_back(0);
    wstring str(_temp.begin(), _temp.end());
    return wideStringToUtf8(str);
}

