/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

Copyright (C) 2019 Mai Vu Tuyen
Contact: maivutuyen.91@gmail.com
Github: https://github.com/tuyenvm/OpenKey
Fanpage: https://www.facebook.com/OpenKeyVN

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.
You can fork, modify, improve this program. If you
redistribute your new version, it MUST be open source.
-----------------------------------------------------------*/
#include "OpenKeyHelper.h"
#include <stdarg.h>
#include <Urlmon.h>
#include <fstream>
#include <sstream>

#pragma comment(lib, "version.lib")
#pragma comment(lib, "Urlmon.lib")

static BYTE* _regData = 0;

static LPCTSTR sk = TEXT("SOFTWARE\\TuyenMai\\OpenKey");
static HKEY hKey;
static LPCTSTR _runOnStartupKeyPath = _T("Software\\Microsoft\\Windows\\CurrentVersion\\Run");
static TCHAR _executePath[MAX_PATH];
static bool _hasGetPath = false;

static DWORD _cacheProcessId = 0, _tempProcessId = 0;
static bool _cacheIsUnknown = false;
static HWND _tempWnd;
static TCHAR _exePath[1024] = { 0 };
static LPCTSTR _exeName = _exePath;
static HANDLE _proc;
static string _exeNameUtf8 = "TheOpenKeyProject";
static string _unknownProgram = "UnknownProgram";

int CF_RTF = RegisterClipboardFormat(_T("Rich Text Format"));
int CF_HTML = RegisterClipboardFormat(_T("HTML Format"));
int CF_OPENKEY = RegisterClipboardFormat(_T("OpenKey Format"));

void OpenKeyHelper::openKey() {
	LONG nError = RegOpenKeyEx(HKEY_CURRENT_USER, sk, 0, KEY_ALL_ACCESS, &hKey);
	if (nError == ERROR_FILE_NOT_FOUND) {
		nError = RegCreateKeyEx(HKEY_CURRENT_USER, sk, 0, NULL, REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, NULL, &hKey, NULL);
	}
	if (nError != ERROR_SUCCESS) {
		hKey = NULL;
		LOG(L"result %d\n", nError);
	}
}

void OpenKeyHelper::setRegInt(LPCTSTR key, const int & val) {
	openKey();
	if (hKey) {
		RegSetValueEx(hKey, key, 0, REG_DWORD, (LPBYTE)&val, sizeof(val));
		RegCloseKey(hKey);
		hKey = NULL;
	}
}

int OpenKeyHelper::getRegInt(LPCTSTR key, const int & defaultValue) {
	openKey();
	int val = defaultValue;
	if (hKey) {
		DWORD size = sizeof(val);
		if (ERROR_SUCCESS != RegQueryValueEx(hKey, key, 0, 0, (LPBYTE)&val, &size)) {
			val = defaultValue;
		}
		RegCloseKey(hKey);
		hKey = NULL;
	}
	return val;
}

void OpenKeyHelper::setRegBinary(LPCTSTR key, const BYTE * pData, const int & size) {
	openKey();
	if (hKey) {
		RegSetValueEx(hKey, key, 0, REG_BINARY, pData, size);
		RegCloseKey(hKey);
		hKey = NULL;
	}
}

BYTE * OpenKeyHelper::getRegBinary(LPCTSTR key, DWORD& outSize) {
	openKey();
	if (_regData) {
		delete[] _regData;
		_regData = NULL;
	}
	outSize = 0;
	if (!hKey) {
		return NULL;
	}
	DWORD size = 0;
	if (ERROR_SUCCESS == RegQueryValueEx(hKey, key, 0, 0, 0, &size) && size > 0) {
		_regData = new BYTE[size];
		if (ERROR_SUCCESS != RegQueryValueEx(hKey, key, 0, 0, _regData, &size)) {
			delete[] _regData;
			_regData = NULL;
			size = 0;
		}
	}
	outSize = size;
	RegCloseKey(hKey);
	hKey = NULL;
	return _regData;
}

static void runHiddenCommand(const wstring& exeName, const wstring& args) {
	wchar_t sysDir[MAX_PATH] = { 0 };
	UINT len = GetSystemDirectoryW(sysDir, MAX_PATH);
	wstring appPath = (len > 0 && len < MAX_PATH) ? (wstring(sysDir) + L"\\" + exeName) : exeName;
	wstring cmd = L"\"" + appPath + L"\" " + args;
	STARTUPINFOW si = { 0 };
	si.cb = sizeof(si);
	si.dwFlags = STARTF_USESHOWWINDOW;
	si.wShowWindow = SW_HIDE;
	PROCESS_INFORMATION pi = { 0 };
	if (CreateProcessW(appPath.c_str(), &cmd[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
		CloseHandle(pi.hThread);
		CloseHandle(pi.hProcess);
	}
}

void OpenKeyHelper::registerRunOnStartup(const int& val) {
	HKEY hStartupKey = NULL;
	if (val) {
		if (vRunAsAdmin) {
			if (ERROR_SUCCESS == RegOpenKeyEx(HKEY_CURRENT_USER, _runOnStartupKeyPath, 0, KEY_SET_VALUE, &hStartupKey)) {
				RegDeleteValue(hStartupKey, _T("OpenKey"));
				RegCloseKey(hStartupKey);
			}
			wstring path = getFullPath();
			wstring args = L"/create /sc onlogon /tn OpenKey /rl highest /tr \"\\\"" + path + L"\\\"\" /f";
			runHiddenCommand(L"schtasks.exe", args);
		} else {
			if (ERROR_SUCCESS == RegOpenKeyEx(HKEY_CURRENT_USER, _runOnStartupKeyPath, 0, KEY_SET_VALUE, &hStartupKey)) {
				wstring quotedPath = L"\"" + getFullPath() + L"\"";
				RegSetValueEx(hStartupKey, _T("OpenKey"), 0, REG_SZ, (const BYTE*)quotedPath.c_str(), ((DWORD)quotedPath.size() + 1) * sizeof(TCHAR));
				RegCloseKey(hStartupKey);
			}
		}
	} else {
		if (ERROR_SUCCESS == RegOpenKeyEx(HKEY_CURRENT_USER, _runOnStartupKeyPath, 0, KEY_SET_VALUE, &hStartupKey)) {
			RegDeleteValue(hStartupKey, _T("OpenKey"));
			RegCloseKey(hStartupKey);
		}
		runHiddenCommand(L"schtasks.exe", L"/delete /tn OpenKey /f");
	}
}

LPTSTR OpenKeyHelper::getExecutePath() {
	if (!_hasGetPath) {
		HMODULE hModule = GetModuleHandleW(NULL);
		GetModuleFileNameW(hModule, _executePath, MAX_PATH);
		_hasGetPath = true;
	}
	return _executePath;
}

string& OpenKeyHelper::getFrontMostAppExecuteName() {
	_tempWnd = GetForegroundWindow();
	if (!_tempWnd) {
		return _unknownProgram;
	}
	_tempProcessId = 0;
	GetWindowThreadProcessId(_tempWnd, &_tempProcessId);
	if (_tempProcessId == 0) {
		return _unknownProgram;
	}
	if (_tempProcessId == _cacheProcessId) {
		return _cacheIsUnknown ? _unknownProgram : _exeNameUtf8;
	}
	_exePath[0] = 0;
	_proc = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, _tempProcessId);
	if (_proc == NULL) {
		_proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, _tempProcessId);
	}
	if (_proc == NULL) {
		_cacheProcessId = _tempProcessId;
		_cacheIsUnknown = true;
		return _unknownProgram;
	}
	DWORD pathLen = GetProcessImageFileName(_proc, _exePath, (DWORD)(sizeof(_exePath) / sizeof(_exePath[0])));
	CloseHandle(_proc);
	_proc = NULL;
	
	if (pathLen == 0 || _exePath[0] == 0) {
		_cacheProcessId = _tempProcessId;
		_cacheIsUnknown = true;
		return _unknownProgram;
	}
	LPCTSTR slash = _tcsrchr(_exePath, _T('\\'));
	_exeName = slash ? (slash + 1) : _exePath;
	if (wcscmp(_exeName, _T("OpenKey64.exe")) == 0 ||
		wcscmp(_exeName, _T("OpenKey32.exe")) == 0 || 
		wcscmp(_exeName, _T("explorer.exe")) == 0) {
		_cacheProcessId = _tempProcessId;
		_cacheIsUnknown = false;
		return _exeNameUtf8;
	}
	int size_needed = WideCharToMultiByte(CP_UTF8, 0, _exeName, (int)lstrlen(_exeName), NULL, 0, NULL, NULL);
	std::string strTo(size_needed, 0);
	WideCharToMultiByte(CP_UTF8, 0, _exeName, (int)lstrlen(_exeName), &strTo[0], size_needed, NULL, NULL);
	_cacheProcessId = _tempProcessId;
	_cacheIsUnknown = false;
	_exeNameUtf8 = strTo;
	//LOG(L"%s\n", utf8ToWideString(_exeNameUtf8).c_str());
	return _exeNameUtf8;
}

string & OpenKeyHelper::getLastAppExecuteName() {
	if (!vUseSmartSwitchKey)
		return getFrontMostAppExecuteName();
	return _exeNameUtf8;
}

wstring OpenKeyHelper::getFullPath() {
	HMODULE hModule = GetModuleHandle(NULL);
	TCHAR path[MAX_PATH];
	GetModuleFileName(hModule, path, MAX_PATH);
	wstring rs(path);
	return rs;
}

wstring OpenKeyHelper::getClipboardText(const int& type) {
	// Try opening the clipboard
	if (!OpenClipboard(nullptr)) {
		return _T("");
	}

	// Get handle of clipboard object for Unicode text
	HANDLE hData = GetClipboardData(type);
	if (hData == nullptr) {
		CloseClipboard();
		return _T("");
	}

	// Lock the handle to get the actual text pointer
	wchar_t * pszText = static_cast<wchar_t*>(GlobalLock(hData));
	if (pszText == nullptr) {
		CloseClipboard();
		return _T("");
	}

	// Save text in a string class instance
	wstring text(pszText);
	
	// Release the lock
	GlobalUnlock(hData);

	// Release the clipboard
	CloseClipboard();
	
	return text;
}

void OpenKeyHelper::setClipboardText(LPCTSTR data, const int & len, const int& type) {
	if (data == nullptr || len <= 0) {
		return;
	}
	HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, (size_t)len * sizeof(WCHAR));
	if (!hMem) {
		return;
	}
	void* pMem = GlobalLock(hMem);
	if (!pMem) {
		GlobalFree(hMem);
		return;
	}
	memcpy(pMem, data, (size_t)len * sizeof(WCHAR));
	GlobalUnlock(hMem);
	if (!OpenClipboard(0)) {
		GlobalFree(hMem);
		return;
	}
	EmptyClipboard();
	if (!SetClipboardData(type, hMem)) {
		GlobalFree(hMem);
	}
	CloseClipboard();
}

bool OpenKeyHelper::quickConvert() {
	//read data from clipboard
	//support Unicode raw string, Rich Text Format and HTML

	if (!OpenClipboard(nullptr)) {
		return false;
	}

	string dataHTML;
	wstring dataUnicode;
	bool hasHTML = false;
	bool hasUnicode = false;

	//HTML
	HANDLE hData = GetClipboardData(CF_HTML);
	if (hData) {
		char* pHTML = static_cast<char*>(GlobalLock(hData));
		if (pHTML) {
			dataHTML = convertUtil(string(pHTML));
			hasHTML = !dataHTML.empty();
			GlobalUnlock(hData);
		}
	}

	//UNICODE
	hData = GetClipboardData(CF_UNICODETEXT);
	if (hData) {
		wchar_t* pUnicode = static_cast<wchar_t*>(GlobalLock(hData));
		if (pUnicode) {
			dataUnicode = utf8ToWideString(convertUtil(wideStringToUtf8(wstring(pUnicode))));
			hasUnicode = !dataUnicode.empty();
			GlobalUnlock(hData);
		}
	}

	if (!hasHTML && !hasUnicode) {
		CloseClipboard();
		return false;
	}

	EmptyClipboard();

	if (hasHTML) {
		size_t htmlBytes = (dataHTML.size() + 1) * sizeof(char);
		HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, htmlBytes);
		if (hMem) {
			void* pMem = GlobalLock(hMem);
			if (pMem) {
				memcpy(pMem, dataHTML.c_str(), htmlBytes);
				GlobalUnlock(hMem);
				if (!SetClipboardData(CF_HTML, hMem)) {
					GlobalFree(hMem);
				}
			} else {
				GlobalFree(hMem);
			}
		}
	}

	if (hasUnicode) {
		size_t uniBytes = (dataUnicode.size() + 1) * sizeof(wchar_t);
		HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, uniBytes);
		if (hMem) {
			void* pMem = GlobalLock(hMem);
			if (pMem) {
				memcpy(pMem, dataUnicode.c_str(), uniBytes);
				GlobalUnlock(hMem);
				if (!SetClipboardData(CF_UNICODETEXT, hMem)) {
					GlobalFree(hMem);
				}
			} else {
				GlobalFree(hMem);
			}
		}
	}

	CloseClipboard();
	return true;
}

DWORD OpenKeyHelper::getVersionNumber() {
	// get the filename of the executable containing the version resource
	TCHAR szFilename[MAX_PATH + 1] = { 0 };
	if (GetModuleFileName(NULL, szFilename, MAX_PATH) == 0) {
		return 0;
	}

	// allocate a block of memory for the version info
	DWORD dummy;
	UINT dwSize = GetFileVersionInfoSize(szFilename, &dummy);
	if (dwSize == 0) {
		return 0;
	}
	std::vector<BYTE> data(dwSize);

	// load the version info
	if (!GetFileVersionInfo(szFilename, NULL, dwSize, &data[0])) {
		return 0;
	}

	LPBYTE lpBuffer = NULL;

	if (VerQueryValue(&data[0], _T("\\"), (VOID FAR * FAR*) & lpBuffer, &dwSize)) {
		if (dwSize) {
			VS_FIXEDFILEINFO* verInfo = (VS_FIXEDFILEINFO*)lpBuffer;
			if (verInfo->dwSignature == 0xfeef04bd) {
				return ((verInfo->dwFileVersionMS >> 16) & 0xffff) |
					(((verInfo->dwFileVersionMS >> 0) & 0xffff) << 8) |
					(((verInfo->dwFileVersionLS >> 16) & 0xffff) << 16);
			}
		}
	}

	return 0;
}

wstring OpenKeyHelper::getVersionString() {
	TCHAR versionBuffer[MAX_PATH];
	DWORD ver = getVersionNumber();
	wsprintfW(versionBuffer, _T("%d.%d.%d"), ver & 0xFF, (ver>>8) & 0xFF, (ver >> 16) & 0xFF);
	return wstring(versionBuffer);

	// get the filename of the executable containing the version resource
	TCHAR szFilename[MAX_PATH + 1] = { 0 };
	if (GetModuleFileName(NULL, szFilename, MAX_PATH) == 0) { 
		return _T("");
	}
}

wstring OpenKeyHelper::getContentOfUrl(LPCTSTR url){
	WCHAR path[MAX_PATH];
	GetTempPath2(MAX_PATH, path);
	wsprintf(path, TEXT("%s\\_OpenKey.tempf"), path);
	HRESULT res = URLDownloadToFile(NULL, url, path, 0, NULL);
	
	if (res == S_OK) {
		std::wifstream t(path);
		std::wstringstream buffer;
		buffer << t.rdbuf();
		t.close();
		DeleteFile(path);
		return buffer.str();
	} else if (res == E_OUTOFMEMORY) {
		
	} else if (res == INET_E_DOWNLOAD_FAILURE) {
		
	} else {
		
	}
	return L"";
}