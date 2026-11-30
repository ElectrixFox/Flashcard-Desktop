#include "deck.h"

#pragma region Deck file

static Record* findNoteType(const Deck* deck, const char* id)
{
for (unsigned int i = 0; i < deck->note_types.cnt; i++)
    {
    const char* found = getValueText(&deck->note_types.items[i], "id");
    if(found && strcmp(found, id) == 0)
        return &deck->note_types.items[i];
    }
return NULL;
}

Record* findByGuid(const Deck* deck, const char* guid)
{
for (unsigned int i = 0; i < deck->notes.cnt; i++)
    {
    const char* found = getValueText(&deck->notes.items[i], "guid");
    if(found && strcmp(found, guid) == 0)
        return &deck->notes.items[i];
    }
return NULL;
}

// the position of a field in a note type, or -1
static int getFieldIndex(const Record* noteType, const char* name)
{
Value* field;
for (int i = 0; (field = findValue(noteType, "field", i)); i++)
    if(strcmp(field->data, name) == 0)
        return i;
return -1;
}

static void CheckNote(const Deck* deck, const Record* nte)
{
const char* type = getValueText(nte, "notetype");
if(!getValueText(nte, "guid") || !getValueText(nte, "noteid") || !getValueText(nte, "tags") || !type)
    Fail("The deck file is damaged.");
const Record* note_type = findNoteType(deck, type);
if(!note_type)
    Fail("The deck file is damaged.");

unsigned int fields = 0;
while(findValue(note_type, "field", fields))
    fields++;
if(!findValue(nte, "field", fields ? fields - 1 : 0) || findValue(nte, "field", fields))
    Fail("The deck file is damaged.");

if(getFieldIndex(note_type, "Front") < 0 || getFieldIndex(note_type, "Back") < 0)
    {
    Text names = {};
    Value* field;
    for (unsigned int i = 0; (field = findValue(note_type, "field", i)); i++)
        {
        if(i)
            AppendString(&names, ", ");
        AppendString(&names, field->data);
        }
    Fail("Unexpected note type (its fields are: %s).", names.data ? names.data : "none");
    }
}

void LoadDeck(Deck* deck, const char* file)
{
RecordList recs = {};
if(!ReadRecords(&recs, file))
    Fail("Cannot read the deck file %s", file);

for (unsigned int i = 0; i < recs.cnt; i++)
    {
    Record* rec = &recs.items[i];
    if(strcmp(rec->type, "deck") == 0 && !deck->info.type)
        deck->info = *rec;
    else if(strcmp(rec->type, "notetype") == 0)
        AppendRecord(&deck->note_types, rec);
    else if(strcmp(rec->type, "note") == 0)
        AppendRecord(&deck->notes, rec);
    else
        Fail("The deck file is damaged.");
    }
free(recs.items);    // the records now belong to the deck

if(!deck->info.type || !getValueText(&deck->info, "id") || !getValueText(&deck->info, "name"))
    Fail("The deck file is damaged.");
for (unsigned int i = 0; i < deck->notes.cnt; i++)
    CheckNote(deck, &deck->notes.items[i]);
}

void SaveDeck(const Deck* deck, const char* file)
{
// a list that only borrows the deck's records
RecordList recs = {};
AppendRecord(&recs, &deck->info);
for (unsigned int i = 0; i < deck->note_types.cnt; i++)
    AppendRecord(&recs, &deck->note_types.items[i]);
for (unsigned int i = 0; i < deck->notes.cnt; i++)
    AppendRecord(&recs, &deck->notes.items[i]);
WriteRecords(&recs, file);
free(recs.items);
}

void FreeDeck(Deck* deck)
{
FreeRecord(&deck->info);
FreeRecords(&deck->note_types);
FreeRecords(&deck->notes);
}

#pragma endregion

#pragma region Snapshot

static void AddCardRecord(RecordList* recs, const Card* crd, const char* guid, int removed)
{
Record rec;
InitRecord(&rec, "card");
AddValue(&rec, "guid", guid);
AddValue(&rec, "removed", removed ? "1" : "0");
AddValue(&rec, "category", crd->category);
AddValue(&rec, "front", crd->front);
AddValue(&rec, "back", crd->back);
AppendRecord(recs, &rec);
}

void SaveSnapshot(const CardList* newCards, const CardList* oldCards, const char* file)
{
RecordList recs = {};
for (unsigned int i = 0; i < newCards->cnt; i++)
    {
    const Card* crd = &newCards->items[i];
    if(crd->approved)
        AddCardRecord(&recs, crd, crd->guid, 0);
    else if(crd->status == CARD_EDITED)    // skipped: ask again next time
        AddCardRecord(&recs, crd->previous, crd->guid, 0);
    // a skipped new card is left out, so it shows as new next time
    }
for (unsigned int i = 0; oldCards && i < oldCards->cnt; i++)
    {
    const Card* crd = &oldCards->items[i];
    if(!crd->matched)
        AddCardRecord(&recs, crd, crd->guid, 1);
    }
WriteRecords(&recs, file);
FreeRecords(&recs);
}

void LoadSnapshot(CardList* cards, const char* file)
{
RecordList recs = {};
if(!ReadRecords(&recs, file))
    Fail("The snapshot is damaged.");

for (unsigned int i = 0; i < recs.cnt; i++)
    {
    const Record* rec = &recs.items[i];
    const char* guid = getValueText(rec, "guid");
    const char* removed = getValueText(rec, "removed");
    const char* category = getValueText(rec, "category");
    const char* front = getValueText(rec, "front");
    const char* back = getValueText(rec, "back");
    if(strcmp(rec->type, "card") != 0 || !guid || !*guid || !removed || !category || !front || !back)
        Fail("The snapshot is damaged.");
    for (unsigned int j = 0; j < cards->cnt; j++)
        if(strcmp(cards->items[j].guid, guid) == 0)
            Fail("The snapshot is damaged.");

    Card crd;
    InitCard(&crd);
    SetString(&crd.guid, guid);
    SetString(&crd.category, category);
    SetString(&crd.front, front);
    SetString(&crd.back, back);
    free(crd.tag);
    crd.tag = MakeTag(category, front, back);
    crd.status = strcmp(removed, "1") == 0 ? CARD_REMOVED : CARD_UNCHANGED;
    AppendCard(cards, &crd);
    }
FreeRecords(&recs);
}

void OpenLastDeck(CardList* cards, const char* snapshotFile, const Deck* deck)
{
LoadSnapshot(cards, snapshotFile);
for (unsigned int i = 0; i < cards->cnt; i++)
    {
    Card* crd = &cards->items[i];
    crd->in_deck = findByGuid(deck, crd->guid) != NULL;
    if(!crd->in_deck && crd->status != CARD_REMOVED)
        {
        ShowCard("missing", crd);
        Fail("A tracked note is missing from the deck.");
        }
    }
}

#pragma endregion

#pragma region GUIDs

// asks python for the GUID of one deck name and front
static char* MakeGuid(const char* deckName, const char* front, const char* workFolder)
{
char* input = Format("%s/front.txt", workFolder);
char* output = Format("%s/guid.txt", workFolder);

RecordList request = {};
Record rec;
InitRecord(&rec, "front");
AddValue(&rec, "key", "0");
AddValue(&rec, "deck", deckName);
AddValue(&rec, "front", front);
AppendRecord(&request, &rec);
WriteRecords(&request, input);

const char* args[] = {"guids", input, "-o", output};
RunPython(4, args);

RecordList reply = {};
if(!ReadRecords(&reply, output) || reply.cnt != 1 || !getValueText(&reply.items[0], "guid"))
    Fail("Python did not return a GUID.");
char* guid = Copy(getValueText(&reply.items[0], "guid"));

FreeRecords(&reply);
FreeRecords(&request);
free(output);
free(input);
return guid;
}

static int isGuidUsed(const char* guid, const CardList* newCards, const CardList* oldCards, const Deck* deck)
{
for (unsigned int i = 0; i < oldCards->cnt; i++)
    if(strcmp(oldCards->items[i].guid, guid) == 0)
        return 1;
for (unsigned int i = 0; i < newCards->cnt; i++)
    if(strcmp(newCards->items[i].guid, guid) == 0)
        return 1;
return findByGuid(deck, guid) != NULL;
}

void AssignGuids(CardList* newCards, const CardList* oldCards, const Deck* deck, const char* workFolder)
{
const char* deck_name = getValueText(&deck->info, "name");
for (unsigned int i = 0; i < newCards->cnt; i++)
    {
    Card* crd = &newCards->items[i];
    if(!crd->approved || crd->status != CARD_NEW || crd->guid[0])
        continue;
    char* ttext = Copy(crd->front);
    for (int n = 2;; n++)
        {
        char* guid = MakeGuid(deck_name, ttext, workFolder);
        if(!isGuidUsed(guid, newCards, oldCards, deck))
            {
            free(crd->guid);
            crd->guid = guid;
            break;
            }
        free(guid);
        free(ttext);
        ttext = Format("%s #%d", crd->front, n);
        }
    free(ttext);
    }
}

#pragma endregion

#pragma region Pictures

void LinkPagesToCards(CardList* cards, const char* folder)
{
char* file = Format("%s/pages.txt", folder);
RecordList pages = {};
if(!ReadRecords(&pages, file))
    Fail("Cannot render the PDF.");
if(pages.cnt != 2 * cards->cnt)
    Fail("Page count does not match (%u pages for %u cards). Recompile the double-sided PDF and check for "
         "overflowing cards.", pages.cnt, cards->cnt);

// render lists the pages in order
for (unsigned int i = 0; i < cards->cnt; i++)
    {
    Card* crd = &cards->items[i];    // .tex order
    crd->front_page = (int)(2 * i + 1);
    crd->back_page = (int)(2 * i + 2);
    const char* front = getValueText(&pages.items[2 * i], "file");
    const char* back = getValueText(&pages.items[2 * i + 1], "file");
    if(!front || !back)
        Fail("Cannot render the PDF.");
    SetString(&crd->front_image, front);
    SetString(&crd->back_image, back);
    }
FreeRecords(&pages);
free(file);
}

#pragma endregion

#pragma region Notes

static Value* getNoteField(const Deck* deck, Record* nte, const char* name)
{
const Record* note_type = findNoteType(deck, getValueText(nte, "notetype"));
if(!note_type)
    return NULL;
int idx = getFieldIndex(note_type, name);
return idx < 0 ? NULL : findValue(nte, "field", idx);
}

static void SetFields(const Deck* deck, Record* nte, const Card* crd)
{
char* front = Format("<img src=\"%s\">", crd->front_image);
char* back = Format("<img src=\"%s\">", crd->back_image);
Value* front_field = getNoteField(deck, nte, "Front");
Value* back_field = getNoteField(deck, nte, "Back");
if(!front_field || !back_field)
    Fail("Unexpected note type.");
SetValue(front_field, front);
SetValue(back_field, back);
free(front);
free(back);
}

// Anki treats tags that differ only in case as the same tag
static int isSameTag(const char* first, const char* second)
{
wchar_t* a = Widen(first);
wchar_t* b = Widen(second);
int same = CompareStringOrdinal(a, -1, b, -1, TRUE) == CSTR_EQUAL;
free(a);
free(b);
return same;
}

static void AddTag(Text* tags, const char* tag)
{
if(tags->len)
    AppendString(tags, " ");
AppendString(tags, tag);
}

// removes the old type tag, adds the new one and keeps every other tag
static void SwapTag(Record* nte, const Card* crd)
{
Value* val = findValue(nte, "tags", 0);
const char* old_tag = crd->previous ? crd->previous->tag : "";
Text tags = {};
Append(&tags, "", 0);
int present = 0;

const char* c = val->data;
while(*c)
    {
    while(*c == ' ')
        c++;
    const char* start = c;
    while(*c && *c != ' ')
        c++;
    if(c == start)
        break;
    char* tag = CopyRange(start, (unsigned int)(c - start));
    int is_new = crd->tag[0] && isSameTag(tag, crd->tag);
    if(is_new)
        present = 1;
    if(is_new || !old_tag[0] || !isSameTag(tag, old_tag))
        AddTag(&tags, tag);
    free(tag);
    }
if(crd->tag[0] && !present)
    AddTag(&tags, crd->tag);

SetValue(val, tags.data);
free(tags.data);
}

static void updateNote(const Deck* deck, Record* nte, const Card* crd)
{
SetFields(deck, nte, crd);
Value* question = getNoteField(deck, nte, "Question");
Value* answer = getNoteField(deck, nte, "Answer");
if(question)
    SetValue(question, "");
if(answer)
    SetValue(answer, "");
if(crd->previous && strcmp(crd->previous->tag, crd->tag) != 0)
    SwapTag(nte, crd);
}

// adds the note to deck->notes and returns it
static Record* NewNote(Deck* deck, const Card* crd, unsigned int position, const char* noteTypeId)
{
const Record* note_type = findNoteType(deck, noteTypeId);
char num[32];

Record nte;
InitRecord(&nte, "note");
AddValue(&nte, "guid", crd->guid);
AddValue(&nte, "noteid", "0");
AddValue(&nte, "notetype", noteTypeId);
AddValue(&nte, "tags", crd->tag);
for (unsigned int i = 0; findValue(note_type, "field", i); i++)
    AddValue(&nte, "field", "");
snprintf(num, sizeof num, "%u", position);
AddValue(&nte, "position", num);
SetFields(deck, &nte, crd);

AppendRecord(&deck->notes, &nte);
return &deck->notes.items[deck->notes.cnt - 1];
}

// the note type of the tracked notes
static char* getTrackedNoteType(const Deck* deck, const CardList* cards)
{
for (unsigned int i = 0; i < cards->cnt; i++)
    {
    if(!cards->items[i].previous)
        continue;
    const Record* nte = findByGuid(deck, cards->items[i].guid);
    if(nte)
        return Copy(getValueText(nte, "notetype"));
    }
if(deck->notes.cnt)
    return Copy(getValueText(&deck->notes.items[0], "notetype"));
if(deck->note_types.cnt && getValueText(&deck->note_types.items[0], "id"))
    return Copy(getValueText(&deck->note_types.items[0], "id"));
Fail("The deck file has no note type.");
}

unsigned int SaveapkgFile(const CardList* cards, Deck* deck, const char* pictureFolder, const char* changesFile,
                          const char* newApkgFile)
{
char* note_type_id = getTrackedNoteType(deck, cards);
// indexes, not pointers: adding a note can move the others
unsigned int* changed = (unsigned int*)Allocate(cards->cnt * sizeof(unsigned int));
unsigned int cnt = 0;

for (unsigned int i = 0; i < cards->cnt; i++)
    {
    const Card* crd = &cards->items[i];
    if(!crd->approved)
        continue;

    Record* nte = NULL;
    if(crd->status == CARD_NEW)
        nte = NewNote(deck, crd, i + 1, note_type_id);
    else if(crd->status == CARD_EDITED || crd->status == CARD_RETAGGED)
        {
        nte = findByGuid(deck, crd->guid);
        if(!nte)
            Fail("A tracked note is missing from the deck.");
        if(crd->status == CARD_EDITED)
            updateNote(deck, nte, crd);
        else
            SwapTag(nte, crd);
        }
    // unchanged and moved cards keep their existing pictures
    if(nte)
        changed[cnt++] = (unsigned int)(nte - deck->notes.items);
    }

if(cnt == 0)
    printf("\nThere is nothing to import, but still run confirm.");
else
    {
    // a list that only borrows the deck's records
    RecordList recs = {};
    AppendRecord(&recs, &deck->info);
    for (unsigned int t = 0; t < deck->note_types.cnt; t++)
        {
        const char* id = getValueText(&deck->note_types.items[t], "id");
        for (unsigned int n = 0; id && n < cnt; n++)
            {
            const Record* nte = &deck->notes.items[changed[n]];
            if(strcmp(getValueText(nte, "notetype"), id) == 0)
                {
                AppendRecord(&recs, &deck->note_types.items[t]);
                break;
                }
            }
        }
    for (unsigned int n = 0; n < cnt; n++)
        AppendRecord(&recs, &deck->notes.items[changed[n]]);
    WriteRecords(&recs, changesFile);
    free(recs.items);

    const char* args[] = {"write", changesFile, "--media", pictureFolder, "-o", newApkgFile};
    RunPython(6, args);
    }

free(changed);
free(note_type_id);
return cnt;
}

unsigned int SaveDeleteList(const CardList* oldCards, Deck* deck, const char* file)
{
RecordList recs = {};
for (unsigned int i = 0; i < oldCards->cnt; i++)
    {
    const Card* crd = &oldCards->items[i];
    if(!crd->delete_note)
        continue;

    char key[32];
    snprintf(key, sizeof key, "%u", recs.cnt);
    Record rec;
    InitRecord(&rec, "guid");
    AddValue(&rec, "key", key);
    AddValue(&rec, "guid", crd->guid);
    AppendRecord(&recs, &rec);

    Record* nte = findByGuid(deck, crd->guid);
    if(nte)
        RemoveRecord(&deck->notes, (unsigned int)(nte - deck->notes.items));
    }
WriteRecords(&recs, file);
unsigned int cnt = recs.cnt;
FreeRecords(&recs);
return cnt;
}

#pragma endregion
