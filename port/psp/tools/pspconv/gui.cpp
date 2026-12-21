// SAPSPConverter.exe: the converter in a window (Windows), adapted from reVC-psp's (dca3-optimizations branch). Pick
// your GTA San Andreas folder and what to make (a game folder for PSP/GAME/, an ISO or a CSO), choose the PSP model,
// the textures and the sound, press Convert. The work is conv.cpp's, in a thread of its own; the window shows its log
// and progress. The port's EBOOT.PBP (or EBOOT-PSP1000.PBP) and its assets folder are found next to the program.
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <commdlg.h>
#include <string>
#include <vector>

#include "conv.h"
#include "fsutil.h"

namespace {

enum {
	ID_SRC = 100, ID_SRC_BROWSE, ID_DST, ID_DST_BROWSE,
	ID_OUT_FOLDER, ID_OUT_ISO, ID_OUT_CSO, ID_DST_LABEL, ID_EBOOT_LABEL, ID_EBOOT, ID_EBOOT_BROWSE,
	ID_PSP2000, ID_PSP1000, ID_TEXTURES, ID_COLOURS, ID_AUDIO, ID_MIPS, ID_BITRATE, ID_SFXHALF,
	ID_UITEXTURES, ID_CONVERT, ID_CANCEL, ID_PROGRESS, ID_LOG,
};
enum {
	WM_APP_LINE = WM_APP + 1,	// lParam: std::string* (UTF-8), freed here
	WM_APP_PROGRESS,	// wParam: 0..1000
	WM_APP_DONE,	// wParam: 1 when it worked
};

HWND gWnd, gLog, gProgress;
HFONT gFont;
HANDLE gThread;
volatile LONG gCancel;
bool gClosing;
conv::Options gOpt;
int gDpi = 96;

int S(int v) { return MulDiv(v, gDpi, 96); }

std::wstring
wide(const std::string &s)
{
	if(s.empty())
		return std::wstring();
	int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
	std::wstring w(n, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
	return w;
}

std::string
utf8(const std::wstring &w)
{
	if(w.empty())
		return std::string();
	int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
	std::string s(n, '\0');
	WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
	return s;
}

std::wstring
text(int id)
{
	HWND h = GetDlgItem(gWnd, id);
	int n = GetWindowTextLengthW(h);
	std::wstring s(n + 1, L'\0');
	GetWindowTextW(h, &s[0], n + 1);
	s.resize(n);
	// (no spaces or quotes around a pasted path)
	while(!s.empty() && (s.back() == L' ' || s.back() == L'"')) s.pop_back();
	while(!s.empty() && (s[0] == L' ' || s[0] == L'"')) s.erase(0, 1);
	return s;
}

bool checked(int id) { return SendDlgItemMessageW(gWnd, id, BM_GETCHECK, 0, 0) == BST_CHECKED; }
int selection(int id) { return (int)SendDlgItemMessageW(gWnd, id, CB_GETCURSEL, 0, 0); }

void
appendLog(const std::wstring &line)
{
	int end = GetWindowTextLengthW(gLog);
	SendMessageW(gLog, EM_SETSEL, end, end);
	std::wstring l = line + L"\r\n";
	SendMessageW(gLog, EM_REPLACESEL, FALSE, (LPARAM)l.c_str());
}

std::wstring
exeFolder(void)
{
	wchar_t path[MAX_PATH * 2];
	DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH * 2);
	std::wstring p(path, n);
	size_t cut = p.find_last_of(L"\\/");
	return cut == std::wstring::npos ? L"." : p.substr(0, cut);
}

// ---- the work, in its thread ----

struct Poster : conv::Listener {
	void line(const std::string &t) override {
		PostMessageW(gWnd, WM_APP_LINE, 0, (LPARAM)new std::string(t));
	}
	void progress(double f) override {
		PostMessageW(gWnd, WM_APP_PROGRESS, (WPARAM)(f * 1000), 0);
	}
	bool cancelled() override {
		return InterlockedCompareExchange(&gCancel, 0, 0) != 0;
	}
};

DWORD WINAPI
work(LPVOID)
{
	Poster p;
	bool ok = false;
	try{
		ok = conv::run(gOpt, p);
	}catch(...){
		p.line("ERROR: the converter stopped unexpectedly");
	}
	PostMessageW(gWnd, WM_APP_DONE, ok ? 1 : 0, 0);
	return 0;
}

void
setRunning(bool running)
{
	static const int inputs[] = { ID_SRC, ID_SRC_BROWSE, ID_DST, ID_DST_BROWSE, ID_PSP2000, ID_PSP1000,
		ID_TEXTURES, ID_COLOURS, ID_AUDIO, ID_MIPS, ID_BITRATE, ID_SFXHALF, ID_UITEXTURES, ID_CONVERT,
		ID_OUT_FOLDER, ID_OUT_ISO, ID_OUT_CSO, ID_EBOOT, ID_EBOOT_BROWSE };
	for(int id : inputs)
		EnableWindow(GetDlgItem(gWnd, id), !running);
	EnableWindow(GetDlgItem(gWnd, ID_CANCEL), running);
}

conv::Output
outputKind(void)
{
	return checked(ID_OUT_ISO) ? conv::OUT_ISO : checked(ID_OUT_CSO) ? conv::OUT_CSO : conv::OUT_FOLDER;
}

// the output's label, and a file name's ending, for the kind chosen
void
outputChanged(void)
{
	conv::Output k = outputKind();
	SetDlgItemTextW(gWnd, ID_DST_LABEL, k == conv::OUT_FOLDER ?
		L"Output folder: a new or empty folder. Its contents go to PSP/GAME/<name>/ with EBOOT.PBP." :
		k == conv::OUT_ISO ? L"ISO file to make (the game with its EBOOT.PBP; Memory Stick: ISO/):" :
		L"CSO file to make (a compressed ISO, smaller, a little slower to load; Memory Stick: ISO/):");
	std::wstring d = text(ID_DST);
	size_t dot = d.find_last_of(L'.'), slash = d.find_last_of(L"\\/");
	bool hasExt = dot != std::wstring::npos && (slash == std::wstring::npos || dot > slash);
	std::wstring ext = hasExt ? d.substr(dot) : L"";
	for(auto &c : ext) c = towlower(c);
	if(!d.empty()){
		if(k == conv::OUT_FOLDER && (ext == L".iso" || ext == L".cso"))
			d = d.substr(0, dot);
		else if(k != conv::OUT_FOLDER){
			if(ext == L".iso" || ext == L".cso") d = d.substr(0, dot);
			d += k == conv::OUT_ISO ? L".iso" : L".cso";
		}
		SetDlgItemTextW(gWnd, ID_DST, d.c_str());
	}
	setRunning(false);
}

// a file to open (EBOOT.PBP) or to save (the ISO or CSO)
void
browseFile(int editId, bool save)
{
	wchar_t path[MAX_PATH * 2];
	std::wstring cur = text(editId);
	wcsncpy(path, cur.c_str(), MAX_PATH * 2 - 1);
	path[MAX_PATH * 2 - 1] = L'\0';
	OPENFILENAMEW of = {};
	of.lStructSize = sizeof(of);
	of.hwndOwner = gWnd;
	of.lpstrFile = path;
	of.nMaxFile = MAX_PATH * 2;
	conv::Output k = outputKind();
	if(save){
		of.lpstrFilter = k == conv::OUT_CSO ? L"CSO files (*.cso)\0*.cso\0" : L"ISO files (*.iso)\0*.iso\0";
		of.lpstrDefExt = k == conv::OUT_CSO ? L"cso" : L"iso";
		of.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
		if(!GetSaveFileNameW(&of))
			return;
	}else{
		of.lpstrFilter = L"EBOOT.PBP\0*.PBP\0All files\0*.*\0";
		of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
		if(!GetOpenFileNameW(&of))
			return;
	}
	SetDlgItemTextW(gWnd, editId, path);
}

bool
folderIsEmpty(const std::string &dir)
{
	std::vector<fs::Entry> e;
	return !fs::list(dir, e) || e.empty();
}

// the EBOOT next to the program for the PSP model chosen
void
ebootForModel(void)
{
	std::wstring e = exeFolder() + (checked(ID_PSP1000) ? L"\\EBOOT-PSP1000.PBP" : L"\\EBOOT.PBP");
	SetDlgItemTextW(gWnd, ID_EBOOT, GetFileAttributesW(e.c_str()) != INVALID_FILE_ATTRIBUTES ? e.c_str() : L"");
}

// the PSP model's defaults in the choices below it
void
modelChanged(void)
{
	conv::Options d;
	conv::defaultsFor(checked(ID_PSP1000) ? conv::PSP_1000 : conv::PSP_2000, d);
	SendDlgItemMessageW(gWnd, ID_TEXTURES, CB_SETCURSEL, d.worldSize == 64 ? 0 : d.worldSize == 256 ? 2 : 1, 0);
	SendDlgItemMessageW(gWnd, ID_UITEXTURES, CB_SETCURSEL, d.uiSize <= 128 ? 0 : d.uiSize >= 512 ? 2 : 1, 0);
	SendDlgItemMessageW(gWnd, ID_COLOURS, CB_SETCURSEL, d.lowColours ? 2 : d.sixteenWhenClose ? 1 : 0, 0);
	SendDlgItemMessageW(gWnd, ID_BITRATE, CB_SETCURSEL, d.bitrate <= 64 ? 0 : d.bitrate <= 80 ? 1 : d.bitrate >= 128 ? 3 : 2, 0);
	SendDlgItemMessageW(gWnd, ID_SFXHALF, BM_SETCHECK, d.sfxHalfRate ? BST_CHECKED : BST_UNCHECKED, 0);
	// (the mipmaps too: the box stayed ticked for the PSP-1000, whose default is none, as the command line's)
	SendDlgItemMessageW(gWnd, ID_MIPS, BM_SETCHECK, d.mips ? BST_CHECKED : BST_UNCHECKED, 0);
	ebootForModel();
}

void
startConversion(void)
{
	conv::Options o;
	o.src = utf8(text(ID_SRC));
	o.dst = utf8(text(ID_DST));
	conv::defaultsFor(checked(ID_PSP1000) ? conv::PSP_1000 : conv::PSP_2000, o);
	int t = selection(ID_TEXTURES);
	o.worldSize = t == 0 ? 64 : t == 2 ? 256 : 128;
	int u = selection(ID_UITEXTURES);
	o.uiSize = u == 0 ? 128 : u == 2 ? 512 : 256;
	int c = selection(ID_COLOURS);
	o.lowColours = c == 2;
	o.sixteenWhenClose = c == 1;
	o.mips = checked(ID_MIPS);
	o.audio = selection(ID_AUDIO) == 1 ? conv::AUDIO_SFX_ONLY : conv::AUDIO_ALL;
	int b = selection(ID_BITRATE);
	o.bitrate = b == 0 ? 64 : b == 1 ? 80 : b == 3 ? 128 : 96;
	o.sfxHalfRate = checked(ID_SFXHALF);
	o.output = outputKind();
	o.eboot = utf8(text(ID_EBOOT));
	o.assets = utf8(exeFolder() + L"\\assets");

	std::string err = conv::checkFolders(o);
	if(!err.empty()){
		MessageBoxW(gWnd, wide(err).c_str(), L"SA PSP Converter", MB_OK | MB_ICONWARNING);
		return;
	}
	if(o.eboot.empty() && o.output == conv::OUT_FOLDER &&
	   MessageBoxW(gWnd, L"There's no EBOOT.PBP next to SAPSPConverter.exe. The game folder will need the port's "
		L"EBOOT.PBP copied into it before it plays.\n\nConvert anyway?", L"SA PSP Converter", MB_YESNO | MB_ICONWARNING) != IDYES)
		return;
	if(!fs::isDir(o.assets)){
		if(MessageBoxW(gWnd, L"The assets folder isn't next to SAPSPConverter.exe. Without it the menus show the PC's "
			L"key names instead of the PSP's buttons.\n\nConvert anyway?", L"SA PSP Converter", MB_YESNO | MB_ICONWARNING) != IDYES)
			return;
		o.assets.clear();
	}
	if(o.output != conv::OUT_FOLDER && fs::exists(o.dst) && !fs::isDir(o.dst) &&
	   MessageBoxW(gWnd, L"That file exists already. Replace it?", L"SA PSP Converter", MB_YESNO | MB_ICONQUESTION) != IDYES)
		return;
	if(o.output == conv::OUT_FOLDER && fs::isDir(o.dst) && !folderIsEmpty(o.dst) &&
	   MessageBoxW(gWnd, L"The output folder isn't empty. Files with the same names will be replaced.\n\nContinue?",
		L"SA PSP Converter", MB_YESNO | MB_ICONQUESTION) != IDYES)
		return;

	gOpt = o;
	InterlockedExchange(&gCancel, 0);
	SetWindowTextW(gLog, L"");
	SendMessageW(gProgress, PBM_SETPOS, 0, 0);
	setRunning(true);
	gThread = CreateThread(nullptr, 0, work, nullptr, 0, nullptr);
	if(gThread == nullptr){
		appendLog(L"ERROR: couldn't start the conversion");
		setRunning(false);
	}
}

void
browse(int editId, const wchar_t *title)
{
	BROWSEINFOW bi = {};
	bi.hwndOwner = gWnd;
	bi.lpszTitle = title;
	bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
	PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
	if(pidl == nullptr)
		return;
	wchar_t path[MAX_PATH];
	if(SHGetPathFromIDListW(pidl, path))
		SetDlgItemTextW(gWnd, editId, path);
	CoTaskMemFree(pidl);
}

// ---- the window ----

HWND
add(const wchar_t *cls, const wchar_t *txt, DWORD style, int x, int y, int w, int h, int id, DWORD exStyle = 0)
{
	HWND c = CreateWindowExW(exStyle, cls, txt, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h),
		gWnd, (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
	SendMessageW(c, WM_SETFONT, (WPARAM)gFont, TRUE);
	return c;
}

void
createControls(void)
{
	const int W = 600, M = 12;
	int y = M;
	add(L"STATIC", L"1. Your GTA San Andreas folder (the PC game, 1.0). It is only read, never changed.", 0, M, y, W, 18, -1);
	y += 20;
	add(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, M, y, W - 100, 24, ID_SRC, WS_EX_CLIENTEDGE);
	add(L"BUTTON", L"Browse...", WS_TABSTOP, M + W - 92, y, 92, 24, ID_SRC_BROWSE);
	y += 34;
	add(L"STATIC", L"2. Make:", 0, M, y + 2, 70, 18, -1);
	add(L"BUTTON", L"Game folder (PSP/GAME)", WS_TABSTOP | WS_GROUP | BS_AUTORADIOBUTTON, M + 72, y, 180, 20, ID_OUT_FOLDER);
	add(L"BUTTON", L"ISO file", BS_AUTORADIOBUTTON, M + 262, y, 100, 20, ID_OUT_ISO);
	add(L"BUTTON", L"CSO file (compressed ISO)", BS_AUTORADIOBUTTON, M + 368, y, 220, 20, ID_OUT_CSO);
	SendDlgItemMessageW(gWnd, ID_OUT_FOLDER, BM_SETCHECK, BST_CHECKED, 0);
	y += 24;
	add(L"STATIC", L"", 0, M, y, W, 18, ID_DST_LABEL);
	y += 20;
	add(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, M, y, W - 100, 24, ID_DST, WS_EX_CLIENTEDGE);
	add(L"BUTTON", L"Browse...", WS_TABSTOP, M + W - 92, y, 92, 24, ID_DST_BROWSE);
	y += 30;
	add(L"STATIC", L"The port's EBOOT.PBP that goes in (found next to this program for the PSP model below):", 0, M, y, W, 18, ID_EBOOT_LABEL);
	y += 20;
	add(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, M, y, W - 100, 24, ID_EBOOT, WS_EX_CLIENTEDGE);
	add(L"BUTTON", L"Browse...", WS_TABSTOP, M + W - 92, y, 92, 24, ID_EBOOT_BROWSE);
	y += 36;

	add(L"BUTTON", L"3. PSP model", BS_GROUPBOX, M, y, W, 76, -1);
	add(L"BUTTON", L"PSP-2000, PSP-3000, PSP Go, PSP Street (E1000): 64 MB", WS_TABSTOP | WS_GROUP | BS_AUTORADIOBUTTON, M + 12, y + 20, W - 24, 20, ID_PSP2000);
	add(L"BUTTON", L"PSP-1000: 32 MB (smaller textures, the PSP-1000 EBOOT)", BS_AUTORADIOBUTTON, M + 12, y + 44, W - 24, 20, ID_PSP1000);
	SendDlgItemMessageW(gWnd, ID_PSP2000, BM_SETCHECK, BST_CHECKED, 0);
	y += 88;

	add(L"STATIC", L"Model textures, largest side:", 0, M, y + 4, 220, 18, -1);
	HWND tex = add(L"COMBOBOX", L"", WS_TABSTOP | WS_GROUP | CBS_DROPDOWNLIST | WS_VSCROLL, M + 230, y, W - 230, 200, ID_TEXTURES);
	const wchar_t *texItems[] = {
		L"64 pixels (least memory; the PSP-1000's)",
		L"128 pixels (the PSP-2000's default)",
		L"256 pixels (sharpest; more pop-in, slower streaming)",
	};
	for(auto s : texItems) SendMessageW(tex, CB_ADDSTRING, 0, (LPARAM)s);
	y += 30;
	// the fonts', HUD's, menus' and loading screens' own size: the model textures' choice doesn't change it
	add(L"STATIC", L"Fonts, HUD and menus, largest side:", 0, M, y + 4, 220, 18, -1);
	HWND ui = add(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, M + 230, y, W - 230, 200, ID_UITEXTURES);
	const wchar_t *uiItems[] = {
		L"128 pixels (least memory; small letters get hard to read)",
		L"256 pixels (the default)",
		L"512 pixels (sharpest letters; the most memory)",
	};
	for(auto s : uiItems) SendMessageW(ui, CB_ADDSTRING, 0, (LPARAM)s);
	y += 30;
	// the fonts', HUD's and menus' keep 256 colours whatever this is
	add(L"STATIC", L"Model textures, colours:", 0, M, y + 4, 220, 18, -1);
	HWND col = add(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, M + 230, y, W - 230, 200, ID_COLOURS);
	const wchar_t *colItems[] = {
		L"256 colours (the most memory)",
		L"16 where they look the same, else 256 (about half the memory; the default)",
		L"16 colours for all (half the memory; smooth shades band)",
	};
	for(auto s : colItems) SendMessageW(col, CB_ADDSTRING, 0, (LPARAM)s);
	y += 30;
	add(L"BUTTON", L"Smaller texture levels (mipmaps): less shimmer in the distance, a third more texture memory",
		WS_TABSTOP | BS_AUTOCHECKBOX, M, y, W, 20, ID_MIPS);
	SendDlgItemMessageW(gWnd, ID_MIPS, BM_SETCHECK, BST_CHECKED, 0);
	y += 28;
	add(L"STATIC", L"Sound:", 0, M, y + 4, 220, 18, -1);
	HWND au = add(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, M + 230, y, W - 230, 200, ID_AUDIO);
	const wchar_t *auItems[] = {
		L"Everything: effects, speech, radio, cutscene music",
		L"Effects and speech only: silent radio (about 1.5 GB smaller)",
	};
	for(auto s : auItems) SendMessageW(au, CB_ADDSTRING, 0, (LPARAM)s);
	SendMessageW(au, CB_SETCURSEL, 0, 0);
	y += 30;
	add(L"STATIC", L"Radio and music quality (MP3):", 0, M, y + 4, 220, 18, -1);
	HWND br = add(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, M + 230, y, W - 230, 200, ID_BITRATE);
	const wchar_t *brItems[] = {
		L"64 kbit/s (smallest: the radio about 190 MB smaller than 96)",
		L"80 kbit/s (about 95 MB smaller than 96)",
		L"96 kbit/s",
		L"128 kbit/s (best, biggest)",
	};
	for(auto s : brItems) SendMessageW(br, CB_ADDSTRING, 0, (LPARAM)s);
	y += 30;
	add(L"BUTTON", L"Sound effects at half their sample rate: half the game's sound memory, a little duller (the PSP-1000's)",
		WS_TABSTOP | BS_AUTOCHECKBOX, M, y, W, 20, ID_SFXHALF);
	y += 34;

	add(L"BUTTON", L"Convert", WS_TABSTOP | BS_DEFPUSHBUTTON, M, y, 120, 28, ID_CONVERT);
	add(L"BUTTON", L"Cancel", WS_TABSTOP, M + 130, y, 100, 28, ID_CANCEL);
	gProgress = add(PROGRESS_CLASSW, L"", 0, M + 240, y + 4, W - 240, 20, ID_PROGRESS);
	SendMessageW(gProgress, PBM_SETRANGE32, 0, 1000);
	y += 38;
	gLog = add(L"EDIT", L"", WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, M, y, W, 200, ID_LOG, WS_EX_CLIENTEDGE);
	SendMessageW(gLog, EM_SETLIMITTEXT, 0, 0);
	appendLog(L"Converts your own copy of GTA San Andreas (PC) for the PSP port. No game files come with this program.");
	appendLog(L"The textures are made the PSP's at the size you choose (in models\\*.img and the loose .txd files),");
	appendLog(L"the sound effects 4-bit ADPCM and the radio MP3s for the PSP's Media Engine; anim, data, models, text");
	appendLog(L"and the rest of audio are copied. A whole game takes a while (the radio most of it).");
	EnableWindow(GetDlgItem(gWnd, ID_CANCEL), FALSE);
	modelChanged();
	outputChanged();
}

LRESULT CALLBACK
wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
	switch(msg){
	case WM_CREATE:
		gWnd = h;
		createControls();
		return 0;
	case WM_COMMAND:
		switch(LOWORD(wp)){
		case ID_SRC_BROWSE: browse(ID_SRC, L"Your GTA San Andreas folder (the one with gta_sa.exe)"); break;
		case ID_DST_BROWSE:
			if(outputKind() == conv::OUT_FOLDER)
				browse(ID_DST, L"The game folder to make (a new or empty one)");
			else
				browseFile(ID_DST, true);
			break;
		case ID_EBOOT_BROWSE: browseFile(ID_EBOOT, false); break;
		case ID_OUT_FOLDER:
		case ID_OUT_ISO:
		case ID_OUT_CSO:
			if(HIWORD(wp) == BN_CLICKED)
				outputChanged();
			break;
		case ID_PSP1000:
		case ID_PSP2000:
			// (the model's defaults: the PSP-1000 has half the memory)
			if(HIWORD(wp) == BN_CLICKED)
				modelChanged();
			break;
		case ID_CONVERT: startConversion(); break;
		case ID_CANCEL:
			if(gThread){
				InterlockedExchange(&gCancel, 1);
				appendLog(L"Cancelling...");
			}
			break;
		}
		return 0;
	case WM_APP_LINE: {
		std::string *s = (std::string*)lp;
		appendLog(wide(*s));
		delete s;
		return 0;
	}
	case WM_APP_PROGRESS:
		SendMessageW(gProgress, PBM_SETPOS, wp, 0);
		return 0;
	case WM_APP_DONE:
		if(gThread){
			WaitForSingleObject(gThread, INFINITE);
			CloseHandle(gThread);
			gThread = nullptr;
		}
		setRunning(false);
		if(gClosing){
			DestroyWindow(h);
			return 0;
		}
		if(wp)
			MessageBoxW(h, outputKind() == conv::OUT_FOLDER ?
				L"Done.\n\nCopy the game folder into PSP/GAME/ on the Memory Stick (for example PSP/GAME/GTASA/)." :
				L"Done.\n\nCopy the file into ISO/ on the Memory Stick and start it with a custom firmware that "
				L"starts ISOs. The PSP-2000/3000/Go version needs the CFW's extra memory setting for it (see the log).",
				L"SA PSP Converter", MB_OK | MB_ICONINFORMATION);
		else if(InterlockedCompareExchange(&gCancel, 0, 0) == 0)
			MessageBoxW(h, L"The conversion stopped: see the log for why.", L"SA PSP Converter", MB_OK | MB_ICONERROR);
		return 0;
	case WM_CLOSE:
		if(gThread){
			if(MessageBoxW(h, L"A conversion is running. Stop it and close?", L"SA PSP Converter", MB_YESNO | MB_ICONQUESTION) == IDYES){
				gClosing = true;
				InterlockedExchange(&gCancel, 1);
			}
			return 0;
		}
		DestroyWindow(h);
		return 0;
	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProcW(h, msg, wp, lp);
}

}

int WINAPI
wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show)
{
	CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES };
	InitCommonControlsEx(&icc);

	HDC dc = GetDC(nullptr);
	gDpi = GetDeviceCaps(dc, LOGPIXELSY);
	ReleaseDC(nullptr, dc);
	NONCLIENTMETRICSW ncm = {};
	ncm.cbSize = sizeof(ncm);
	if(SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0))
		gFont = CreateFontIndirectW(&ncm.lfMessageFont);
	else
		gFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

	WNDCLASSEXW wc = {};
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = wndProc;
	wc.hInstance = inst;
	wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
	wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
	wc.lpszClassName = L"SAPSPConverter";
	wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
	if(wc.hIcon == nullptr)
		wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
	RegisterClassExW(&wc);

	DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
	RECT r = { 0, 0, S(624), S(774) };
	AdjustWindowRect(&r, style, FALSE);
	HWND w = CreateWindowExW(0, wc.lpszClassName, L"GTA San Andreas PSP Converter", style,
		CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
	if(w == nullptr)
		return 1;
	ShowWindow(w, show);
	UpdateWindow(w);

	MSG m;
	while(GetMessageW(&m, nullptr, 0, 0) > 0){
		if(!IsDialogMessageW(w, &m)){
			TranslateMessage(&m);
			DispatchMessageW(&m);
		}
	}
	CoUninitialize();
	return 0;
}
