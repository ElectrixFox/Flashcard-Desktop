#include "tex.h"

static const char* BEGIN_CARD = "\\begin{flashcard}";
static const char* END_CARD = "\\end{flashcard}";

// CHECK THESE against read_tex in the old pdf_to_anki.py: the design does not
// list which environments and words count
static const char* TYPE_NAMES[] =
    {
    "definition", "theorem", "lemma", "proposition", "corollary", "example",
    "remark", "axiom", "conjecture", "property"
    };
static const unsigned int TYPE_COUNT = sizeof TYPE_NAMES / sizeof TYPE_NAMES[0];

static const char* MATH_ENVIRONMENTS[] =
    {
    "math", "displaymath", "equation", "align", "gather", "multline"
    };
static const unsigned int MATH_COUNT = sizeof MATH_ENVIRONMENTS / sizeof MATH_ENVIRONMENTS[0];

struct TexText
    {
    // the file as it is
    char* raw;
    unsigned int raw_len;

    // no byte-order mark, windows endings or comments
    char* clean;
    unsigned int len;
    unsigned int* origin;    // where each byte of clean is in raw
    };

struct CardSpan    // offsets into clean
    {
    unsigned int begin, end;    // the whole environment
    unsigned int category, category_len;
    unsigned int front, front_len;
    unsigned int back, back_len;
    };

#pragma region Cards

void InitCard(Card* crd)
{
memset(crd, 0, sizeof *crd);
crd->category = Copy("");
crd->front = Copy("");
crd->back = Copy("");
crd->tag = Copy("");
crd->guid = Copy("");
crd->front_image = Copy("");
crd->back_image = Copy("");
crd->status = CARD_UNCHANGED;
}

void AppendCard(CardList* list, const Card* crd)
{
if(list->cnt == list->cap)
    {
    list->cap = list->cap ? list->cap * 2 : 64;
    list->items = (Card*)Reallocate(list->items, list->cap * sizeof(Card));
    }
list->items[list->cnt++] = *crd;
}

void FreeCards(CardList* list)
{
for (unsigned int i = 0; i < list->cnt; i++)
    {
    Card* crd = &list->items[i];
    free(crd->category);
    free(crd->front);
    free(crd->back);
    free(crd->tag);
    free(crd->guid);
    free(crd->front_image);
    free(crd->back_image);
    }
free(list->items);
memset(list, 0, sizeof *list);
}

#pragma endregion

#pragma region Tags

static int isLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

static const char* findName(const char* const* names, unsigned int cnt, const char* start, unsigned int len)
{
if(len > 0 && start[len - 1] == '*')
    len--;
for (unsigned int i = 0; i < cnt; i++)
    if(strlen(names[i]) == len && _strnicmp(names[i], start, len) == 0)
        return names[i];
return NULL;
}

// the category without commands, braces and dollar signs
static char* getPlainText(const char* text)
{
Text plain = {};
Append(&plain, "", 0);
for (const char* c = text; *c; c++)
    {
    if(*c == '\\')
        {
        if(isLetter(c[1]))    // a command
            {
            while(isLetter(c[1]))
                c++;
            Append(&plain, " ", 1);
            }
        else if(c[1] == '\\' || c[1] == ' ')    // a break or space
            {
            c++;
            Append(&plain, " ", 1);
            }
        // otherwise keep the escaped character that follows
        }
    else if(*c == '~')
        Append(&plain, " ", 1);
    else if(*c != '{' && *c != '}' && *c != '$')
        Append(&plain, c, 1);
    }
char* result = Clean(plain.data);
free(plain.data);
return result;
}

// the first theorem-style environment in the back
static const char* getEnvironmentType(const char* back)
{
const char* found = back;
while((found = strstr(found, "\\begin{")) != NULL)
    {
    found += 7;
    const char* end = strchr(found, '}');
    if(!end)
        break;
    const char* name = findName(TYPE_NAMES, TYPE_COUNT, found, (unsigned int)(end - found));
    if(name)
        return name;
    }
return NULL;
}

// the first type word in the front, outside maths
static const char* getWordType(const char* front)
{
int dollars = 0;    // inside $...$ or $$...$$
int depth = 0;      // inside \(..\), \[..\] or a maths environment

for (const char* c = front; *c;)
    {
    if(*c == '$')
        {
        c += c[1] == '$' ? 2 : 1;
        dollars = !dollars;
        }
    else if(*c == '\\')
        {
        if(c[1] == '(' || c[1] == '[')
            {
            depth++;
            c += 2;
            }
        else if(c[1] == ')' || c[1] == ']')
            {
            if(depth > 0)
                depth--;
            c += 2;
            }
        else if(strncmp(c, "\\begin{", 7) == 0 || strncmp(c, "\\end{", 5) == 0)
            {
            int opening = c[1] == 'b';
            const char* name = c + (opening ? 7 : 5);
            const char* end = strchr(name, '}');
            if(!end)
                break;
            if(findName(MATH_ENVIRONMENTS, MATH_COUNT, name, (unsigned int)(end - name)))
                {
                if(opening)
                    depth++;
                else if(depth > 0)
                    depth--;
                }
            c = end + 1;
            }
        else    // skip the command name
            {
            c++;
            if(isLetter(*c))
                while(isLetter(*c))
                    c++;
            else if(*c)
                c++;
            }
        }
    else if(isLetter(*c))
        {
        const char* start = c;
        while(isLetter(*c))
            c++;
        if(!dollars && depth == 0)
            {
            const char* name = findName(TYPE_NAMES, TYPE_COUNT, start, (unsigned int)(c - start));
            if(name)
                return name;
            }
        }
    else
        c++;
    }
return NULL;
}

// lowercase, with each run of other characters made into one hyphen
static char* getTagFromType(const char* type)
{
wchar_t* wide = Widen(type);
unsigned int len = wcslen(wide);
CharLowerBuffW(wide, len);

wchar_t* tag = (wchar_t*)Allocate((len + 1) * sizeof(wchar_t));
unsigned int cnt = 0;
int in_run = 0;
for (unsigned int i = 0; i < len; i++)
    {
    wchar_t c = wide[i];
    int keep = IsCharAlphaNumericW(c) || c == L'_' || c == L':' || c == L'-' || (c >= 0xD800 && c <= 0xDFFF);
    if(keep)
        {
        tag[cnt++] = c;
        in_run = 0;
        }
    else if(!in_run)
        {
        tag[cnt++] = L'-';
        in_run = 1;
        }
    }

unsigned int start = 0;
while(start < cnt && tag[start] == L'-')
    start++;
while(cnt > start && tag[cnt - 1] == L'-')
    cnt--;
tag[cnt] = L'\0';

char* result = Narrow(tag + start);
free(tag);
free(wide);
return result;
}

char* MakeTag(const char* category, const char* front, const char* back)
{
char* plain = getPlainText(category);
const char* type = plain;
if(!*type)
    type = getEnvironmentType(back);
if(!type)
    type = getWordType(front);
char* tag = getTagFromType(type ? type : "");
free(plain);
return tag;
}

#pragma endregion

#pragma region Reading

static void RemoveComments(TexText* tex)
{
const char* raw = tex->raw;
unsigned int len = tex->raw_len;
tex->clean = (char*)Allocate(len + 1);
tex->origin = (unsigned int*)Allocate((len + 1) * sizeof(unsigned int));

unsigned int out = 0;
unsigned int i = 0;
if(len >= 3 && memcmp(raw, "\xEF\xBB\xBF", 3) == 0)
    i = 3;

while(i < len)
    {
    if(raw[i] == '\r' && i + 1 < len && raw[i + 1] == '\n')
        {
        i++;
        continue;
        }
    if(raw[i] == '%')
        {
        unsigned int slashes = 0;
        while(slashes < out && tex->clean[out - 1 - slashes] == '\\')
            slashes++;
        if(slashes % 2 == 0)    // a comment: keep the line ending
            {
            while(i < len && raw[i] != '\n' && !(raw[i] == '\r' && i + 1 < len && raw[i + 1] == '\n'))
                i++;
            continue;
            }
        }
    tex->clean[out] = raw[i];
    tex->origin[out] = i;
    out++;
    i++;
    }
tex->len = out;
tex->origin[out] = len;
}

static void LoadTex(TexText* tex, const char* texFile)
{
memset(tex, 0, sizeof *tex);
tex->raw = ReadWholeFile(texFile, &tex->raw_len);
if(!tex->raw)
    Fail("Cannot open the .tex file.");
if(strlen(tex->raw) != tex->raw_len || !isValidUtf8(tex->raw, tex->raw_len))
    Fail("The .tex file is not UTF-8 text.");
RemoveComments(tex);
}

static void FreeTex(TexText* tex)
{
free(tex->raw);
free(tex->clean);
free(tex->origin);
}

// *pos is at `open`. moves it past the matching `close`
static int SkipGroup(const char* text, unsigned int* pos, char open, char close)
{
int depth = 0;
for (unsigned int i = *pos; text[i]; i++)
    {
    if(text[i] == '\\')
        {
        if(text[i + 1])
            i++;    // skip the next character
        }
    else if(text[i] == open)
        depth++;
    else if(text[i] == close)
        {
        depth--;
        if(depth == 0)
            {
            *pos = i + 1;
            return 1;
            }
        }
    }
return 0;
}

// 1: found a card, 0: no more cards, -1: malformed (span->begin is set)
static int ScanCard(const char* text, unsigned int from, CardSpan* span)
{
memset(span, 0, sizeof *span);
const char* begin = strstr(text + from, BEGIN_CARD);
if(!begin)
    return 0;
span->begin = (unsigned int)(begin - text);

unsigned int i = span->begin + strlen(BEGIN_CARD);
while(isSpace(text[i]))
    i++;

if(text[i] == '[')
    {
    unsigned int start = i + 1;
    if(!SkipGroup(text, &i, '[', ']'))
        return -1;
    span->category = start;
    span->category_len = i - 1 - start;
    while(isSpace(text[i]))
        i++;
    }

if(text[i] != '{')
    return -1;
unsigned int start = i + 1;
if(!SkipGroup(text, &i, '{', '}'))
    return -1;
span->front = start;
span->front_len = i - 1 - start;

// the back runs to the matching \end{flashcard}
span->back = i;
int depth = 1;
while(text[i])
    {
    if(strncmp(text + i, BEGIN_CARD, strlen(BEGIN_CARD)) == 0)
        {
        depth++;
        i += strlen(BEGIN_CARD);
        }
    else if(strncmp(text + i, END_CARD, strlen(END_CARD)) == 0)
        {
        depth--;
        if(depth == 0)
            {
            span->back_len = i - span->back;
            span->end = i + strlen(END_CARD);
            return 1;
            }
        i += strlen(END_CARD);
        }
    else if(text[i] == '\\' && text[i + 1] == '\\')
        i += 2;    // a line break, not the start of a command
    else
        i++;
    }
return -1;
}

static int getLine(const char* text, unsigned int pos)
{
int line = 1;
for (unsigned int i = 0; i < pos; i++)
    if(text[i] == '\n')
        line++;
return line;
}

static void ParseCards(CardList* cards, const TexText* tex)
{
CardSpan span;
unsigned int from = 0;
for (;;)
    {
    int found = ScanCard(tex->clean, from, &span);
    if(found == 0)
        break;
    if(found < 0)
        Fail("Malformed flashcard (line %d).", getLine(tex->clean, span.begin));

    Card crd;
    InitCard(&crd);
    free(crd.category);
    free(crd.front);
    free(crd.back);
    free(crd.tag);
    crd.category = CopyRange(tex->clean + span.category, span.category_len);
    crd.front = CopyRange(tex->clean + span.front, span.front_len);
    crd.back = CopyRange(tex->clean + span.back, span.back_len);
    crd.tag = MakeTag(crd.category, crd.front, crd.back);
    crd.line = getLine(tex->clean, span.begin);
    AppendCard(cards, &crd);
    from = span.end;
    }
if(cards->cnt == 0)
    Fail("Malformed flashcard: the .tex has no flashcard.");
}

void ParseTexFile(CardList* cards, const char* texFile)
{
TexText tex;
LoadTex(&tex, texFile);
ParseCards(cards, &tex);
FreeTex(&tex);
}

#pragma endregion

#pragma region Saving

// appends text, using the file's line endings
static void AppendLines(Text* out, const char* text, int windows)
{
for (const char* c = text; *c; c++)
    {
    if(*c == '\n' && windows)
        Append(out, "\r", 1);
    Append(out, c, 1);
    }
}

static void AppendCardSource(Text* out, const Card* crd, int windows)
{
AppendString(out, BEGIN_CARD);
if(crd->category[0])
    {
    AppendString(out, "[");
    AppendLines(out, crd->category, windows);
    AppendString(out, "]");
    }
AppendString(out, "{");
AppendLines(out, crd->front, windows);
AppendString(out, "}");

unsigned int len = strlen(crd->back);
if(len == 0 || !isSpace(crd->back[0]))
    AppendString(out, " ");
AppendLines(out, crd->back, windows);
if(len > 0 && !isSpace(crd->back[len - 1]))
    AppendString(out, " ");
AppendString(out, END_CARD);
}

void SaveTexFile(const CardList* cards, const char* texFile)
{
TexText tex;
LoadTex(&tex, texFile);
CardList on_cards = {};
ParseCards(&on_cards, &tex);
if(on_cards.cnt != cards->cnt)
    Fail("The cards do not match the .tex.");

int windows = strstr(tex.raw, "\r\n") != NULL;
Text out = {};
CardSpan span;
unsigned int from = 0;
unsigned int copied = 0;    // how much of the raw file is in `out`
int replaced = 0;

for (unsigned int i = 0; i < cards->cnt; i++)
    {
    ScanCard(tex.clean, from, &span);
    from = span.end;

    const Card* crd = &cards->items[i];
    const Card* old = &on_cards.items[i];
    if(strcmp(crd->category, old->category) == 0 && strcmp(crd->front, old->front) == 0 &&
       strcmp(crd->back, old->back) == 0)
        continue;
    unsigned int start = tex.origin[span.begin];
    Append(&out, tex.raw + copied, start - copied);
    AppendCardSource(&out, crd, windows);
    copied = tex.origin[span.end - 1] + 1;
    replaced = 1;
    }

if(replaced)
    {
    Append(&out, tex.raw + copied, tex.raw_len - copied);

    // refuse to save text that would no longer read as the same cards
    TexText check = {};
    check.raw = out.data;
    check.raw_len = out.len;
    RemoveComments(&check);
    unsigned int cnt = 0;
    unsigned int pos = 0;
    int found;
    while((found = ScanCard(check.clean, pos, &span)) == 1)
        {
        cnt++;
        pos = span.end;
        }
    if(found < 0 || cnt != cards->cnt)
        Fail("Not saving: an edited card would break the .tex (check its brackets).");
    free(check.clean);
    free(check.origin);

    WriteWholeFile(texFile, out.data, out.len);
    }

free(out.data);
FreeCards(&on_cards);
FreeTex(&tex);
}

#pragma endregion
