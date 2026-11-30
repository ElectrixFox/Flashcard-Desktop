// the three commands: link, update and confirm
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>
#include <shellapi.h>

#include "compare.h"
#include "deck.h"
#include "records.h"
#include "system.h"
#include "tex.h"

static const char* USAGE =
    "Usage:\n"
    "  flashcards link <export.apkg> <cards.tex> <deck name>\n"
    "  flashcards update <cards.tex> <cards.pdf> <update.apkg>\n"
    "  flashcards confirm <cards.tex>";

struct TexFiles    // the files kept beside the .tex
    {
    char* snapshot;
    char* pending;
    char* deck;
    char* pending_deck;
    char* pending_delete;
    };

#pragma region Names

static TexFiles getTexFiles(const char* texFile)
{
unsigned int len = strlen(texFile);
if(endsWith(texFile, ".tex"))
    len -= 4;
char* stem = CopyRange(texFile, len);

TexFiles fls;
fls.snapshot = Format("%s.snapshot", stem);
fls.pending = Format("%s.pending", stem);
fls.deck = Format("%s.deck", stem);
fls.pending_deck = Format("%s.deck.pending", stem);
fls.pending_delete = Format("%s.delete.pending", stem);
free(stem);
return fls;
}

// the .tex file name without its folder and ".tex"
static char* getTexName(const char* texFile)
{
const char* name = texFile;
for (const char* c = texFile; *c; c++)
    if(*c == '/' || *c == '\\' || *c == ':')
        name = c + 1;
unsigned int len = strlen(name);
if(endsWith(name, ".tex"))
    len -= 4;
return CopyRange(name, len);
}

#pragma endregion

#pragma region Link

static void ParsingapkgFile(Deck* deck, const char* apkgFile, const char* deckName, const char* deckFile)
{
const char* args[] = {"read", apkgFile, "--deck", deckName, "-o", deckFile};
RunPython(6, args);
LoadDeck(deck, deckFile);
}

static int isNoteLinked(const CardList* cards, const char* guid)
{
for (unsigned int i = 0; i < cards->cnt; i++)
    if(strcmp(cards->items[i].guid, guid) == 0)
        return 1;
return 0;
}

static void ShowNote(const char* label, const Record* nte)
{
printf("\n  %s note nid:%s  tags: %s", label, getValueText(nte, "noteid"), getValueText(nte, "tags"));
}

// pairs each card with the note whose GUID the old script would have made
static void LinkByGuid(CardList* cards, const Deck* deck, const char* texFile, const char* deckName)
{
char* work_folder = PrepareWorkFolder();
char* input = Format("%s/fronts.txt", work_folder);
char* output = Format("%s/guids.txt", work_folder);
char* tex_name = getTexName(texFile);
const char* names[] = {deckName, tex_name};

RecordList fronts = {};
for (unsigned int i = 0; i < cards->cnt; i++)
    for (int n = 0; n < 2; n++)
        {
        char key[32];
        snprintf(key, sizeof key, "%u", i);
        Record rec;
        InitRecord(&rec, "front");
        AddValue(&rec, "key", key);
        AddValue(&rec, "deck", names[n]);
        AddValue(&rec, "front", cards->items[i].front);
        AppendRecord(&fronts, &rec);
        }
WriteRecords(&fronts, input);

const char* args[] = {"guids", input, "-o", output};
RunPython(4, args);

RecordList guids = {};
if(!ReadRecords(&guids, output) || guids.cnt != fronts.cnt)
    Fail("Python did not return the GUIDs.");

// two results for each card, in the order they were asked for
for (unsigned int i = 0; i < cards->cnt; i++)
    {
    Card* crd = &cards->items[i];
    const char* rejected = "";
    for (unsigned int n = 0; n < 2 && !crd->guid[0]; n++)
        {
        const char* guid = getValueText(&guids.items[2 * i + n], "guid");
        if(!guid || strcmp(guid, rejected) == 0)
            continue;
        const Record* nte = findByGuid(deck, guid);
        if(!nte || isNoteLinked(cards, guid))
            continue;

        printf("\n");
        ShowCard("card", crd);
        ShowNote("matching", nte);
        if(AskYesNo("Link this card to this note?"))
            SetString(&crd->guid, guid);
        else
            rejected = guid;
        }
    }

FreeRecords(&guids);
FreeRecords(&fronts);
free(tex_name);
free(output);
free(input);
free(work_folder);
RemoveWorkFolder();
}

// the cards left over are paired by hand
static void LinkByHand(CardList* cards, const Deck* deck)
{
const Record** notes = (const Record**)Allocate(deck->notes.cnt * sizeof(Record*));

for (unsigned int i = 0; i < cards->cnt; i++)
    {
    Card* crd = &cards->items[i];
    if(crd->guid[0])
        continue;

    unsigned int cnt = 0;
    for (unsigned int n = 0; n < deck->notes.cnt; n++)
        {
        const Record* nte = &deck->notes.items[n];
        if(!isNoteLinked(cards, getValueText(nte, "guid")))
            notes[cnt++] = nte;
        }
    if(cnt == 0)
        break;

    printf("\n");
    ShowCard("unlinked card", crd);
    for (unsigned int n = 0; n < cnt; n++)
        {
        char label[32];
        snprintf(label, sizeof label, "%u)", n + 1);
        ShowNote(label, notes[n]);
        }
    printf("\n  0) it is a new card");
    printf("\nLook a note up in Anki's browser by searching for its nid:.");
    unsigned int choice = AskChoice("Which note is this card?", cnt);
    if(choice)
        SetString(&crd->guid, getValueText(notes[choice - 1], "guid"));
    }
free(notes);
}

static void LinkFirstRun(const char* texFile, const Deck* deck, const char* deckName, const char* snapshotFile)
{
CardList cards = {};
ParseTexFile(&cards, texFile);    // the .tex that matches the deck

LinkByGuid(&cards, deck, texFile, deckName);
LinkByHand(&cards, deck);

unsigned int linked = 0;
for (unsigned int i = 0; i < cards.cnt; i++)
    {
    Card* crd = &cards.items[i];
    crd->approved = crd->guid[0] != '\0';
    crd->status = crd->approved ? CARD_UNCHANGED : CARD_NEW;
    if(crd->approved)
        linked++;
    }
SaveSnapshot(&cards, NULL, snapshotFile);

printf("\n\nLinked %u cards; %u will show as new in the next update.", linked, cards.cnt - linked);
FreeCards(&cards);
}

static void RunLink(const char* apkgFile, const char* texFile, const char* deckName)
{
TexFiles fls = getTexFiles(texFile);
if(!isFile(apkgFile))
    Fail("Cannot open the .apkg file.");
if(!isFile(texFile))
    Fail("Cannot open the .tex file.");
if(isFile(fls.snapshot))
    Fail("The deck is already linked.");

Deck deck = {};
ParsingapkgFile(&deck, apkgFile, deckName, fls.deck);
LinkFirstRun(texFile, &deck, deckName, fls.snapshot);
printf("\nWritten: %s and %s", fls.deck, fls.snapshot);
printf("\nNext: edit the .tex, compile it and run update.");
FreeDeck(&deck);
}

#pragma endregion

#pragma region Update

static void PrintCounts(const CardList* newCards, const CardList* oldCards)
{
unsigned int unchanged = 0, moved = 0, retagged = 0, edited = 0, replaced = 0;
unsigned int added = 0, skipped = 0, removed = 0, deleting = 0;

for (unsigned int i = 0; i < newCards->cnt; i++)
    {
    const Card* crd = &newCards->items[i];
    if(!crd->approved)
        skipped++;
    else if(crd->status == CARD_UNCHANGED)
        unchanged++;
    else if(crd->status == CARD_MOVED)
        moved++;
    else if(crd->status == CARD_RETAGGED)
        retagged++;
    else if(crd->status == CARD_NEW)
        added++;
    else if(isReplacement(crd))
        replaced++;
    else
        edited++;
    }
for (unsigned int i = 0; i < oldCards->cnt; i++)
    {
    if(oldCards->items[i].newly_removed)
        removed++;
    if(oldCards->items[i].delete_note)
        deleting++;
    }
printf("\n\n%u unchanged, %u moved, %u retagged, %u edited, %u replaced, %u new, %u skipped, %u removed "
       "(%u to delete).", unchanged, moved, retagged, edited, replaced, added, skipped, removed, deleting);
}

static void RunUpdate(const char* texFile, const char* pdfFile, const char* newApkgFile)
{
TexFiles fls = getTexFiles(texFile);
if(isFile(fls.pending) || isFile(fls.pending_deck) || isFile(fls.pending_delete))
    Fail("Confirm the last update or delete its pending files first.");
if(!isFile(fls.snapshot))
    Fail("Run link first.");
if(!isFile(fls.deck))
    Fail("No saved deck file. Run link first.");
if(!isFile(texFile))
    Fail("Cannot open the .tex file.");
if(!isFile(pdfFile))
    Fail("Cannot render the PDF.");
if(!endsWith(newApkgFile, ".apkg"))
    Fail("The output must be a new .apkg file.");
if(isOlder(pdfFile, texFile) && !AskYesNo("The PDF may be out of date. Continue?"))
    {
    printf("\nNothing was changed.");
    return;
    }

Deck deck = {};
CardList old_cards = {};
CardList new_cards = {};
LoadDeck(&deck, fls.deck);
OpenLastDeck(&old_cards, fls.snapshot, &deck);
ParseTexFile(&new_cards, texFile);
CompareCards(&old_cards, &new_cards);
AskApprovals(&new_cards);
AskRemovals(&old_cards);

char* work_folder = PrepareWorkFolder();
char* picture_folder = Format("%s/pictures", work_folder);
char* changes_file = Format("%s/changes.txt", work_folder);

AssignGuids(&new_cards, &old_cards, &deck, work_folder);
const char* render[] = {"render", pdfFile, "-o", picture_folder};
RunPython(4, render);
LinkPagesToCards(&new_cards, picture_folder);
unsigned int notes = SaveapkgFile(&new_cards, &deck, picture_folder, changes_file, newApkgFile);
// the pending deck is written last; confirm relies on that
SaveDeleteList(&old_cards, &deck, fls.pending_delete);
SaveSnapshot(&new_cards, &old_cards, fls.pending);
SaveDeck(&deck, fls.pending_deck);
RemoveWorkFolder();

PrintCounts(&new_cards, &old_cards);
printf("\nWritten: %s, %s and %s", fls.pending, fls.pending_deck, fls.pending_delete);
if(notes)
    {
    printf("\nWritten: %s (%u notes)", newApkgFile, notes);
    printf("\nNext: import %s with learning progress and deck presets switched off, close Anki and run confirm.",
           newApkgFile);
    }
else
    printf("\nNext: close Anki and run confirm.");

free(changes_file);
free(picture_folder);
free(work_folder);
FreeCards(&new_cards);
FreeCards(&old_cards);
FreeDeck(&deck);
}

#pragma endregion

#pragma region Confirm

static void RunConfirm(const char* texFile)
{
TexFiles fls = getTexFiles(texFile);
if(!isFile(fls.deck))
    Fail("No saved deck file. Run link first.");

// a confirm that was interrupted may have only some of these left
int pending = isFile(fls.pending);
int pending_deck = isFile(fls.pending_deck);
int pending_delete = isFile(fls.pending_delete);
if(!pending && !pending_deck && !pending_delete)
    Fail("Nothing to confirm.");
if(pending && !pending_deck)
    Fail("The last update did not finish. Delete its pending files and run update again.");

if(!AskYesNo("Has any update file been imported?"))
    {
    printf("\nNothing was changed. Import it, close Anki and run confirm.");
    return;
    }

if(pending_delete)
    {
    RecordList removals = {};
    if(!ReadRecords(&removals, fls.pending_delete))
        Fail("The delete list is damaged.");
    if(removals.cnt)
        {
        Deck deck = {};
        LoadDeck(&deck, pending_deck ? fls.pending_deck : fls.deck);
        if(!isFile(COLLECTION_PATH))
            Fail("Cannot open the collection. Check the path and close Anki.");
        const char* args[] = {"delete", fls.pending_delete, "--collection", COLLECTION_PATH,
                              "--deck", getValueText(&deck.info, "name")};
        RunPython(6, args);
        FreeDeck(&deck);
        }
    FreeRecords(&removals);
    }

if(pending)
    MoveOver(fls.pending, fls.snapshot);
if(pending_deck)
    MoveOver(fls.pending_deck, fls.deck);
RemoveFile(fls.pending_delete);

printf("\nConfirmed.\nNext: open Anki and sync, then sync your files.");
}

#pragma endregion

#pragma region Main

// messages start with \n, so the last one still needs ending
static void EndLine(void) { printf("\n"); }

int main()
{
SetConsoleOutputCP(CP_UTF8);
atexit(EndLine);

// the ordinary argv cannot hold non-English file or deck names
int cnt = 0;
wchar_t** wide = CommandLineToArgvW(GetCommandLineW(), &cnt);
if(!wide)
    Fail("Cannot read the command line.");
char** args = (char**)Allocate(cnt * sizeof(char*));
for (int i = 0; i < cnt; i++)
    args[i] = Narrow(wide[i]);
LocalFree(wide);

const char* command = cnt > 1 ? args[1] : "";
if(strcmp(command, "link") == 0 && cnt == 5)
    RunLink(args[2], args[3], args[4]);
else if(strcmp(command, "update") == 0 && cnt == 5)
    RunUpdate(args[2], args[3], args[4]);
else if(strcmp(command, "confirm") == 0 && cnt == 3)
    RunConfirm(args[2]);
else if(strcmp(command, "link") == 0 || strcmp(command, "update") == 0 || strcmp(command, "confirm") == 0)
    Fail("Wrong number of arguments.\n%s", USAGE);
else
    Fail("Unknown command.\n%s", USAGE);
return 0;
}

#pragma endregion
