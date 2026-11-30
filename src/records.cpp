#include "records.h"

// the format:
//   FCX 1
//   record <number of values>
//   <type>
//   <name> <length in bytes>     (repeated for each value, followed by
//   <bytes>                       the bytes and a new line)

struct Reader    // where we are up to in a file
    {
    const char* data;
    unsigned int len;
    unsigned int pos;
    };

#pragma region Records

void InitRecord(Record* rec, const char* type)
{
memset(rec, 0, sizeof *rec);
rec->type = Copy(type);
}

static void AddValueRange(Record* rec, const char* name, unsigned int nameLen, const char* data, unsigned int len)
{
if(rec->cnt == rec->cap)
    {
    rec->cap = rec->cap ? rec->cap * 2 : 8;
    rec->vals = (Value*)Reallocate(rec->vals, rec->cap * sizeof(Value));
    }
Value* val = &rec->vals[rec->cnt++];
val->name = CopyRange(name, nameLen);
val->data = CopyRange(data, len);
val->len = len;
}

void AddValue(Record* rec, const char* name, const char* data)
{
AddValueRange(rec, name, strlen(name), data, strlen(data));
}

Value* findValue(const Record* rec, const char* name, unsigned int nth)
{
for (unsigned int i = 0; i < rec->cnt; i++)
    {
    if(strcmp(rec->vals[i].name, name) != 0)
        continue;
    if(nth == 0)
        return &rec->vals[i];
    nth--;
    }
return NULL;
}

const char* getValueText(const Record* rec, const char* name)
{
Value* val = findValue(rec, name, 0);
return val ? val->data : NULL;
}

void SetValue(Value* val, const char* data)
{
SetString(&val->data, data);
val->len = strlen(val->data);
}

void AppendRecord(RecordList* list, const Record* rec)
{
if(list->cnt == list->cap)
    {
    list->cap = list->cap ? list->cap * 2 : 16;
    list->items = (Record*)Reallocate(list->items, list->cap * sizeof(Record));
    }
list->items[list->cnt++] = *rec;
}

void RemoveRecord(RecordList* list, unsigned int idx)
{
FreeRecord(&list->items[idx]);
memmove(&list->items[idx], &list->items[idx + 1], (list->cnt - idx - 1) * sizeof(Record));
list->cnt--;
}

void FreeRecord(Record* rec)
{
for (unsigned int i = 0; i < rec->cnt; i++)
    {
    free(rec->vals[i].name);
    free(rec->vals[i].data);
    }
free(rec->vals);
free(rec->type);
memset(rec, 0, sizeof *rec);
}

void FreeRecords(RecordList* list)
{
for (unsigned int i = 0; i < list->cnt; i++)
    FreeRecord(&list->items[i]);
free(list->items);
memset(list, 0, sizeof *list);
}

#pragma endregion

#pragma region Reading

static int ReadLine(Reader* reader, const char** line, unsigned int* len)
{
const char* start = reader->data + reader->pos;
const char* end = (const char*)memchr(start, '\n', reader->len - reader->pos);
if(!end)
    return 0;
*line = start;
*len = (unsigned int)(end - start);
reader->pos += *len + 1;
return 1;
}

// digits only. nothing in a file can be larger than the file itself
static int ReadNumber(const char* text, unsigned int len, unsigned int limit, unsigned int* num)
{
if(len == 0)
    return 0;
*num = 0;
for (unsigned int i = 0; i < len; i++)
    {
    if(text[i] < '0' || text[i] > '9')
        return 0;
    unsigned int digit = text[i] - '0';
    if(digit > limit || *num > (limit - digit) / 10)    // checked before it can overflow
        return 0;
    *num = *num * 10 + digit;
    }
return 1;
}

static int ReadRecord(Reader* reader, Record* rec)
{
const char* line;
unsigned int len, cnt;

if(!ReadLine(reader, &line, &len) || len < 8 || memcmp(line, "record ", 7) != 0 ||
   !ReadNumber(line + 7, len - 7, reader->len, &cnt))
    return 0;
if(!ReadLine(reader, &line, &len) || len == 0)
    return 0;
rec->type = CopyRange(line, len);

for (unsigned int i = 0; i < cnt; i++)
    {
    if(!ReadLine(reader, &line, &len))
        return 0;
    unsigned int space = len;
    while(space > 0 && line[space - 1] != ' ')
        space--;
    unsigned int bytes;
    if(space < 2 || !ReadNumber(line + space, len - space, reader->len, &bytes))
        return 0;
    if(bytes >= reader->len - reader->pos || reader->data[reader->pos + bytes] != '\n')
        return 0;
    AddValueRange(rec, line, space - 1, reader->data + reader->pos, bytes);
    reader->pos += bytes + 1;
    }
return 1;
}

int ReadRecords(RecordList* recs, const char* file)
{
unsigned int len = 0;
char* data = ReadWholeFile(file, &len);
if(!data)
    return 0;

Reader reader = {data, len, 0};
const char* line;
unsigned int line_len;
int good = ReadLine(&reader, &line, &line_len) && line_len == 5 && memcmp(line, "FCX 1", 5) == 0;

while(good && reader.pos < reader.len)
    {
    Record rec = {};
    good = ReadRecord(&reader, &rec);
    if(good)
        AppendRecord(recs, &rec);
    else
        FreeRecord(&rec);
    }
free(data);
return good;
}

#pragma endregion

#pragma region Writing

void WriteRecords(const RecordList* recs, const char* file)
{
Text out = {};
char num[64];
AppendString(&out, "FCX 1\n");
for (unsigned int i = 0; i < recs->cnt; i++)
    {
    const Record* rec = &recs->items[i];
    snprintf(num, sizeof num, "record %u\n", rec->cnt);
    AppendString(&out, num);
    AppendString(&out, rec->type);
    AppendString(&out, "\n");
    for (unsigned int j = 0; j < rec->cnt; j++)
        {
        const Value* val = &rec->vals[j];
        AppendString(&out, val->name);
        snprintf(num, sizeof num, " %u\n", val->len);
        AppendString(&out, num);
        Append(&out, val->data, val->len);
        AppendString(&out, "\n");
        }
    }
WriteWholeFile(file, out.data, out.len);
free(out.data);
}

#pragma endregion
