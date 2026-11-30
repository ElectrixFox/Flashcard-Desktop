#include "system.h"

namespace fs = std::filesystem;

#pragma region Settings

// check these on each computer

// "" means the folder holding the .exe. a full path also works
static const char* WORK_PARENT = "";

// your Anki collection. replace NAME and the profile name
const char* COLLECTION_PATH = "C:/Users/NAME/AppData/Roaming/Anki2/User 1/collection.anki2";

// the python that has genanki, PyMuPDF and anki installed
static const wchar_t* PYTHON = L"python";

static int work_in_use = 0;

#pragma endregion

#pragma region Errors

void Fail(const char* format, ...)
{
va_list args;
va_start(args, format);
printf("\nERROR: ");
vprintf(format, args);
va_end(args);
RemoveWorkFolder();
exit(1);
}

#pragma endregion

#pragma region Memory

void* Allocate(unsigned int size)
{
void* memory = calloc(1, size ? size : 1);
if(!memory)
    Fail("Out of memory.");
return memory;
}

void* Reallocate(void* memory, unsigned int size)
{
void* larger = realloc(memory, size ? size : 1);
if(!larger)
    Fail("Out of memory.");
return larger;
}

#pragma endregion

#pragma region Strings

char* CopyRange(const char* start, unsigned int len)
{
char* copy = (char*)Allocate(len + 1);
memcpy(copy, start, len);
return copy;
}

char* Copy(const char* text) { return CopyRange(text, strlen(text)); }

char* Format(const char* format, ...)
{
va_list args;
va_start(args, format);
int len = vsnprintf(NULL, 0, format, args);
va_end(args);
if(len < 0)
    Fail("Cannot format a string.");

char* result = (char*)Allocate(len + 1);
va_start(args, format);
vsnprintf(result, len + 1, format, args);
va_end(args);
return result;
}

void SetString(char** target, const char* text)
{
char* tcopy = Copy(text);    // text may be the old string
free(*target);
*target = tcopy;
}

void Append(Text* text, const char* data, unsigned int len)
{
if(text->len + len + 1 > text->cap)
    {
    unsigned int cap = text->cap ? text->cap : 64;
    while(text->len + len + 1 > cap)
        cap *= 2;
    text->data = (char*)Reallocate(text->data, cap);
    text->cap = cap;
    }
memcpy(text->data + text->len, data, len);
text->len += len;
text->data[text->len] = '\0';
}

void AppendString(Text* text, const char* data) { Append(text, data, strlen(data)); }

char* Clean(const char* text)
{
char* clean = (char*)Allocate(strlen(text) + 1);
unsigned int len = 0;
int pending = 0;    // a space is owed before the next character
for (const char* c = text; *c; c++)
    if(isSpace(*c))
        pending = len > 0;
    else
        {
        if(pending)
            clean[len++] = ' ';
        pending = 0;
        clean[len++] = *c;
        }
clean[len] = '\0';
return clean;
}

int isSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }

wchar_t* Widen(const char* text)
{
int len = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
if(len == 0)
    Fail("Cannot convert text from UTF-8.");
wchar_t* wide = (wchar_t*)Allocate(len * sizeof(wchar_t));
MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, len);
return wide;
}

char* Narrow(const wchar_t* text)
{
int len = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
if(len == 0)
    Fail("Cannot convert text to UTF-8.");
char* narrow = (char*)Allocate(len);
WideCharToMultiByte(CP_UTF8, 0, text, -1, narrow, len, NULL, NULL);
return narrow;
}

int isValidUtf8(const char* data, unsigned int len)
{
if(len == 0)
    return 1;
return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, data, (int)len, NULL, 0) != 0;
}

int endsWith(const char* text, const char* ending)
{
unsigned int text_len = strlen(text);
unsigned int end_len = strlen(ending);
return text_len >= end_len && _stricmp(text + text_len - end_len, ending) == 0;
}

#pragma endregion

#pragma region Files

int isFile(const char* path)
{
wchar_t* wide = Widen(path);
DWORD attrs = GetFileAttributesW(wide);
free(wide);
return attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY);
}

static int getWriteTime(const char* path, FILETIME* time)
{
wchar_t* wide = Widen(path);
WIN32_FILE_ATTRIBUTE_DATA data;
int found = GetFileAttributesExW(wide, GetFileExInfoStandard, &data) != 0;
free(wide);
if(found)
    *time = data.ftLastWriteTime;
return found;
}

int isOlder(const char* path, const char* than)
{
FILETIME tfirst, tsecond;
return getWriteTime(path, &tfirst) && getWriteTime(than, &tsecond) && CompareFileTime(&tfirst, &tsecond) < 0;
}

static FILE* OpenFile(const char* path, const wchar_t* mode)
{
wchar_t* wide = Widen(path);
FILE* file = _wfopen(wide, mode);
free(wide);
return file;
}

char* ReadWholeFile(const char* path, unsigned int* len)
{
FILE* file = OpenFile(path, L"rb");
if(!file)
    return NULL;

Text content = {};
Append(&content, "", 0);
char buf[65536];
unsigned int got;
while((got = (unsigned int)fread(buf, 1, sizeof buf, file)) > 0)
    Append(&content, buf, got);

int failed = ferror(file) != 0;
fclose(file);
if(failed)
    {
    free(content.data);
    return NULL;
    }
*len = content.len;
return content.data;
}

void WriteWholeFile(const char* path, const char* data, unsigned int len)
{
char* tpath = Format("%s.tmp", path);
FILE* file = OpenFile(tpath, L"wb");
if(!file)
    Fail("Cannot write %s", path);
int written = fwrite(data, 1, len, file) == len;
if(fclose(file) != 0)
    written = 0;
if(!written)
    {
    RemoveFile(tpath);
    Fail("Cannot write %s", path);
    }
MoveOver(tpath, path);
free(tpath);
}

void MoveOver(const char* from, const char* to)
{
wchar_t* wide_from = Widen(from);
wchar_t* wide_to = Widen(to);
if(!MoveFileExW(wide_from, wide_to, MOVEFILE_REPLACE_EXISTING))
    Fail("Cannot replace %s (Windows error %lu).", to, GetLastError());
free(wide_from);
free(wide_to);
}

void RemoveFile(const char* path)
{
wchar_t* wide = Widen(path);
if(!DeleteFileW(wide) && GetLastError() != ERROR_FILE_NOT_FOUND)
    printf("\nWARNING: cannot delete %s", path);
free(wide);
}

#pragma endregion

#pragma region Work folder

// returns an empty path if Windows can't give the .exe's location
static fs::path ExeFolder(void)
{
wchar_t path[MAX_PATH];
DWORD len = GetModuleFileNameW(NULL, path, MAX_PATH);
if(len == 0 || len == MAX_PATH)
    return fs::path();
return fs::path(path).parent_path();
}

static fs::path WorkFolder(void) { return ExeFolder() / WORK_PARENT / "work"; }

char* PrepareWorkFolder(void)
{
// an empty ExeFolder would make "work" mean a folder wherever we were run
if(ExeFolder().empty())
    Fail("Cannot find the folder of the program.");

fs::path work = WorkFolder();
std::error_code error;
fs::remove_all(work, error);
if(error)
    Fail("Cannot clear the work folder.");
fs::create_directories(work, error);
if(error)
    Fail("Cannot create the work folder.");
work_in_use = 1;
return Narrow(work.wstring().c_str());
}

void RemoveWorkFolder(void)
{
if(!work_in_use)
    return;
work_in_use = 0;
std::error_code error;
fs::remove_all(WorkFolder(), error);
}

#pragma endregion

#pragma region Python

// quotes one argument the way Windows programs split their command lines
static void AppendQuoted(Text* line, const char* arg)
{
AppendString(line, line->len ? " \"" : "\"");
unsigned int slashes = 0;
for (const char* c = arg; *c; c++)
    {
    if(*c == '\\')
        slashes++;
    else
        {
        if(*c == '"')
            for (unsigned int i = 0; i <= slashes; i++)
                AppendString(line, "\\");
        slashes = 0;
        }
    Append(line, c, 1);
    }
for (unsigned int i = 0; i < slashes; i++)
    AppendString(line, "\\");
AppendString(line, "\"");
}

void RunPython(int cnt, const char* const* args)
{
if(ExeFolder().empty())
    Fail("Cannot find the folder of the program.");
char* script = Narrow((ExeFolder() / "anki_tool.py").wstring().c_str());
char* python = Narrow(PYTHON);

Text line = {};
AppendQuoted(&line, python);
AppendQuoted(&line, script);
for (int i = 0; i < cnt; i++)
    AppendQuoted(&line, args[i]);
wchar_t* command = Widen(line.data);

fflush(stdout);
STARTUPINFOW startup = {};
startup.cb = sizeof startup;
PROCESS_INFORMATION process = {};
if(!CreateProcessW(NULL, command, NULL, NULL, TRUE, 0, NULL, NULL, &startup, &process))
    Fail("Cannot run Python. Check that it is on PATH.");
WaitForSingleObject(process.hProcess, INFINITE);
DWORD code = 1;
GetExitCodeProcess(process.hProcess, &code);
CloseHandle(process.hProcess);
CloseHandle(process.hThread);

free(command);
free(line.data);
free(script);
free(python);
// python has already printed what went wrong
if(code != 0)
    Fail("Stopped. No pending file was saved or made current.");
}

#pragma endregion

#pragma region Questions

// reads one line without its ending. stops the program if there is no input
static void ReadAnswer(char* answer, unsigned int size)
{
fflush(stdout);
if(!fgets(answer, (int)size, stdin))
    Fail("Stopped: no answer was given.");
if(!strchr(answer, '\n'))
    {
    int c;
    while((c = getchar()) != '\n' && c != EOF)
        ;
    answer[0] = '\0';    // too long to be a valid answer
    }
answer[strcspn(answer, "\r\n")] = '\0';
}

int AskYesNo(const char* question)
{
char answer[32];
for (;;)
    {
    printf("\n%s (y/n) ", question);
    ReadAnswer(answer, sizeof answer);
    if(_stricmp(answer, "y") == 0)
        return 1;
    if(_stricmp(answer, "n") == 0)
        return 0;
    printf("\nInvalid choice.");
    }
}

unsigned int AskChoice(const char* question, unsigned int highest)
{
char answer[32];
for (;;)
    {
    printf("\n%s (0-%u) ", question, highest);
    ReadAnswer(answer, sizeof answer);
    char* end = answer;
    unsigned long choice = strtoul(answer, &end, 10);
    if(answer[0] >= '0' && answer[0] <= '9' && *end == '\0' && choice <= highest)
        return (unsigned int)choice;
    printf("\nInvalid choice.");
    }
}

#pragma endregion
