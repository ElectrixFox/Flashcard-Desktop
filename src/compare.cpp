#include "compare.h"

#pragma region Cards

// two texts "match" when Clean gives the same result for both
static int isTextMatch(const char* first, const char* second)
{
char* a = Clean(first);
char* b = Clean(second);
int match = strcmp(a, b) == 0;
free(a);
free(b);
return match;
}

// cards are "the same" when their fronts match and their backs match
static int isSameCard(const Card* first, const Card* second)
{
return isTextMatch(first->front, second->front) && isTextMatch(first->back, second->back);
}

static int isFrontOrBackMatch(const Card* first, const Card* second)
{
return isTextMatch(first->front, second->front) || isTextMatch(first->back, second->back);
}

int isReplacement(const Card* newCard) { return !isFrontOrBackMatch(newCard->previous, newCard); }

void ShowCard(const char* label, const Card* crd)
{
char* category = Clean(crd->category);
char* front = Clean(crd->front);
char* back = Clean(crd->back);
printf("\n  %s", label);
if(crd->line)
    printf(" (line %d)", crd->line);
if(*category)
    printf(" [%s]", category);
printf("\n    front: %s\n    back:  %s", front, back);
free(category);
free(front);
free(back);
}

#pragma endregion

#pragma region Matching

static void Match(Card* oldCard, Card* newCard, CARD_STATUS status)
{
SetString(&newCard->guid, oldCard->guid);
if(!oldCard->in_deck)    // its note was deleted earlier
    newCard->status = CARD_NEW;
else if((status == CARD_UNCHANGED || status == CARD_MOVED) && strcmp(oldCard->tag, newCard->tag) != 0)
    newCard->status = CARD_RETAGGED;
else
    newCard->status = status;
newCard->previous = oldCard;
oldCard->matched = 1;
}

static void Replace(Card* oldCard, Card* newCard)
{
Match(oldCard, newCard, CARD_EDITED);
newCard->approved = 1;    // the user has already agreed
}

static int isUnmatchedActive(const Card* oldCard) { return !oldCard->matched && oldCard->status != CARD_REMOVED; }

static int isUnmatchedNew(const Card* newCard) { return newCard->previous == NULL; }

// matches the cards that are the same and in the same order
static void LongestCommonSequence(CardList* oldCards, CardList* newCards, unsigned int* anchorOld,
                                  unsigned int* anchorNew, unsigned int* anchorCnt)
{
// only the cards that are not removed take part
unsigned int* active = (unsigned int*)Allocate(oldCards->cnt * sizeof(unsigned int));
unsigned int n = 0;
for (unsigned int i = 0; i < oldCards->cnt; i++)
    if(oldCards->items[i].status != CARD_REMOVED)
        active[n++] = i;
unsigned int m = newCards->cnt;

// lens[i][j] = longest common sequence of old[i..] and new[j..]
unsigned int width = m + 1;
int* lens = (int*)Allocate((n + 1) * width * sizeof(int));
int* same = (int*)Allocate(n * m * sizeof(int));
for (unsigned int i = n; i-- > 0;)
    for (unsigned int j = m; j-- > 0;)
        {
        same[i * m + j] = isSameCard(&oldCards->items[active[i]], &newCards->items[j]);
        if(same[i * m + j])
            lens[i * width + j] = 1 + lens[(i + 1) * width + j + 1];
        else
            {
            int skip_old = lens[(i + 1) * width + j];
            int skip_new = lens[i * width + j + 1];
            lens[i * width + j] = skip_old > skip_new ? skip_old : skip_new;
            }
        }

unsigned int i = 0, j = 0;
*anchorCnt = 0;
while(i < n && j < m)
    {
    if(same[i * m + j])
        {
        anchorOld[*anchorCnt] = active[i];
        anchorNew[*anchorCnt] = j;
        (*anchorCnt)++;
        i++;
        j++;
        }
    else if(lens[(i + 1) * width + j] >= lens[i * width + j + 1])
        i++;
    else
        j++;
    }
free(same);
free(lens);
free(active);
}

// lists the candidates and lets the user pick one
static Card* ChooseCard(const char* question, Card** cands, unsigned int cnt)
{
for (unsigned int i = 0; i < cnt; i++)
    {
    char label[32];
    snprintf(label, sizeof label, "%u)", i + 1);
    ShowCard(label, cands[i]);
    }
printf("\n  0) none of these");
unsigned int choice = AskChoice(question, cnt);
return choice ? cands[choice - 1] : NULL;
}

// the edits and replacements between two anchors
static void CompareGap(CardList* oldCards, CardList* newCards, unsigned int oldFrom, unsigned int oldTo,
                       unsigned int newFrom, unsigned int newTo)
{
Card** gone = (Card**)Allocate(oldCards->cnt * sizeof(Card*));
Card** added = (Card**)Allocate(newCards->cnt * sizeof(Card*));
Card** cands = (Card**)Allocate(newCards->cnt * sizeof(Card*));
unsigned int gone_cnt = 0, added_cnt = 0;

for (unsigned int i = oldFrom; i < oldTo; i++)
    if(isUnmatchedActive(&oldCards->items[i]))
        gone[gone_cnt++] = &oldCards->items[i];
for (unsigned int j = newFrom; j < newTo; j++)
    if(isUnmatchedNew(&newCards->items[j]))
        added[added_cnt++] = &newCards->items[j];

// pairs whose front or back matches are edits
for (unsigned int g = 0; g < gone_cnt; g++)
    {
    unsigned int cnt = 0;
    for (unsigned int a = 0; a < added_cnt; a++)
        if(isUnmatchedNew(added[a]) && isFrontOrBackMatch(gone[g], added[a]))
            cands[cnt++] = added[a];
    if(cnt == 0)
        continue;

    unsigned int rivals = 0;    // old cards wanting the only candidate
    for (unsigned int other = 0; other < gone_cnt; other++)
        if(!gone[other]->matched && isFrontOrBackMatch(gone[other], cands[0]))
            rivals++;

    if(cnt == 1 && rivals == 1)
        Match(gone[g], cands[0], CARD_EDITED);
    else
        {
        printf("\nWhich card is this one now?");
        ShowCard("old", gone[g]);
        Card* chosen = ChooseCard("Edited into", cands, cnt);
        if(chosen)
            Match(gone[g], chosen, CARD_EDITED);
        }
    }

// whatever is left may be replacements
unsigned int gone_left = 0, added_left = 0;
for (unsigned int g = 0; g < gone_cnt; g++)
    if(!gone[g]->matched)
        gone[gone_left++] = gone[g];
for (unsigned int a = 0; a < added_cnt; a++)
    if(isUnmatchedNew(added[a]))
        added[added_left++] = added[a];

if(gone_left == 1 && added_left == 1)
    {
    printf("\n");
    ShowCard("old", gone[0]);
    ShowCard("new", added[0]);
    if(AskYesNo("Is this a replacement?"))
        Replace(gone[0], added[0]);
    }
else if(gone_left > 0 && added_left > 0)
    {
    printf("\nWhich of these are replacements?");
    for (unsigned int g = 0; g < gone_left; g++)
        {
        unsigned int cnt = 0;
        for (unsigned int a = 0; a < added_left; a++)
            if(isUnmatchedNew(added[a]))
                cands[cnt++] = added[a];
        if(cnt == 0)
            break;
        ShowCard("old", gone[g]);
        Card* chosen = ChooseCard("Replaced by", cands, cnt);
        if(chosen)
            Replace(gone[g], chosen);
        }
    }

free(cands);
free(added);
free(gone);
}

void CompareCards(CardList* oldCards, CardList* newCards)
{
unsigned int* anchor_old = (unsigned int*)Allocate(newCards->cnt * sizeof(unsigned int));
unsigned int* anchor_new = (unsigned int*)Allocate(newCards->cnt * sizeof(unsigned int));
unsigned int anchors = 0;

// unchanged cards
LongestCommonSequence(oldCards, newCards, anchor_old, anchor_new, &anchors);
for (unsigned int a = 0; a < anchors; a++)
    Match(&oldCards->items[anchor_old[a]], &newCards->items[anchor_new[a]], CARD_UNCHANGED);

// moved cards, including restored ones
for (unsigned int j = 0; j < newCards->cnt; j++)
    {
    Card* new_card = &newCards->items[j];
    if(!isUnmatchedNew(new_card))
        continue;
    for (unsigned int i = 0; i < oldCards->cnt; i++)
        {
        Card* old_card = &oldCards->items[i];
        if(!old_card->matched && isSameCard(old_card, new_card))
            {
            Match(old_card, new_card, CARD_MOVED);
            break;
            }
        }
    }

// each gap before, between and after the anchors
unsigned int old_from = 0, new_from = 0;
for (unsigned int a = 0; a <= anchors; a++)
    {
    unsigned int old_to = a < anchors ? anchor_old[a] : oldCards->cnt;
    unsigned int new_to = a < anchors ? anchor_new[a] : newCards->cnt;
    CompareGap(oldCards, newCards, old_from, old_to, new_from, new_to);
    old_from = old_to + 1;
    new_from = new_to + 1;
    }

// moved and edited
for (unsigned int j = 0; j < newCards->cnt; j++)
    {
    Card* new_card = &newCards->items[j];
    for (unsigned int i = 0; i < oldCards->cnt && isUnmatchedNew(new_card); i++)
        {
        Card* old_card = &oldCards->items[i];
        if(!isUnmatchedActive(old_card) || !isFrontOrBackMatch(old_card, new_card))
            continue;
        printf("\n");
        ShowCard("old", old_card);
        ShowCard("new", new_card);
        if(AskYesNo("Same card, moved and edited?"))
            Match(old_card, new_card, CARD_EDITED);
        }
    }

// a removed card may still have a replacement
Card** cands = (Card**)Allocate(newCards->cnt * sizeof(Card*));
for (unsigned int i = 0; i < oldCards->cnt; i++)
    {
    Card* old_card = &oldCards->items[i];
    if(!isUnmatchedActive(old_card))
        continue;
    unsigned int cnt = 0;
    for (unsigned int j = 0; j < newCards->cnt; j++)
        if(isUnmatchedNew(&newCards->items[j]))
            cands[cnt++] = &newCards->items[j];
    if(cnt == 0)
        break;
    printf("\nThis card is no longer in the .tex:");
    ShowCard("old", old_card);
    Card* chosen = ChooseCard("Replaced by", cands, cnt);
    if(chosen)
        Replace(old_card, chosen);
    }

for (unsigned int j = 0; j < newCards->cnt; j++)
    if(isUnmatchedNew(&newCards->items[j]))
        newCards->items[j].status = CARD_NEW;
for (unsigned int i = 0; i < oldCards->cnt; i++)
    if(isUnmatchedActive(&oldCards->items[i]))
        {
        oldCards->items[i].status = CARD_REMOVED;
        oldCards->items[i].newly_removed = 1;
        }

free(cands);
free(anchor_new);
free(anchor_old);
}

#pragma endregion

#pragma region Questions

void AskApprovals(CardList* newCards)
{
// the change list
for (unsigned int i = 0; i < newCards->cnt; i++)
    {
    const Card* crd = &newCards->items[i];
    const char* change = NULL;
    switch (crd->status)
        {
        case CARD_MOVED:
            change = "Moved";
            break;
        case CARD_RETAGGED:
            change = "Retagged";
            break;
        case CARD_EDITED:
            change = isReplacement(crd) ? "Replaced" : "Edited";
            break;
        case CARD_NEW:
            change = "New";
            break;
        default:
            break;
        }
    if(change)
        {
        char* front = Clean(crd->front);
        printf("\n%-9s line %d: %s", change, crd->line, front);
        free(front);
        }
    }

for (unsigned int i = 0; i < newCards->cnt; i++)
    {
    Card* crd = &newCards->items[i];
    if(crd->status == CARD_UNCHANGED || crd->status == CARD_MOVED || crd->status == CARD_RETAGGED)
        crd->approved = 1;
    else if(!crd->approved)
        {
        printf("\n");
        if(crd->status == CARD_EDITED)
            ShowCard("old", crd->previous);
        ShowCard("new", crd);
        crd->approved = AskYesNo(crd->status == CARD_EDITED ? "Write this edit?" : "Add this new card?");
        }
    }
}

void AskRemovals(CardList* oldCards)
{
for (unsigned int i = 0; i < oldCards->cnt; i++)
    {
    Card* crd = &oldCards->items[i];
    if(!crd->newly_removed)
        continue;
    printf("\n");
    ShowCard("removed", crd);
    // a card kept here is saved as removed, so it is not asked about again
    crd->delete_note = AskYesNo("Does this card need to be removed?");
    }
}

#pragma endregion
