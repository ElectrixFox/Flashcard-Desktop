#pragma once
#include "system.h"

enum CARD_STATUS
    {
    CARD_UNCHANGED,
    CARD_MOVED,
    CARD_RETAGGED,
    CARD_EDITED,
    CARD_NEW,
    CARD_REMOVED
    };

struct Card
    {
    // text stuff
    char* category;    // "" when the card has none
    char* front;       // comments removed, spacing untouched
    char* back;
    char* tag;         // type tag, worked out when the card is read
    int line;          // line in the .tex

    // anki stuff
    char* guid;        // links the card to its Anki note, "" until known

    // picture stuff
    int front_page;    // pages of the compiled PDF
    int back_page;
    char* front_image;    // picture file names
    char* back_image;

    // comparison stuff
    CARD_STATUS status;
    int approved;         // write this card's new version
    int matched;          // old card: found again in the new .tex
    int in_deck;          // old card: its note is in the saved deck
    int newly_removed;    // removed since the last run
    int delete_note;      // removed card: delete its note
    Card* previous;       // new card: the old card it matched (not owned)
    };

struct CardList
    {
    Card* items;
    unsigned int cnt;
    unsigned int cap;
    };

#pragma region Cards

/**
 * Sets up an empty card
 *
 * @param crd The card
 */
void InitCard(Card* crd);

/**
 * Adds a card to the end of a list
 *
 * @param list The list
 * @param crd The card
 *
 * @note The list takes over the card's strings
 * @warning Pointers to cards in the list may stop being valid
 */
void AppendCard(CardList* list, const Card* crd);

/**
 * Frees every card of a list and the list itself
 *
 * @param list The list
 */
void FreeCards(CardList* list);

#pragma endregion

#pragma region Tex

/**
 * Gets the type tag of a card
 *
 * @param category The category of the card
 * @param front The front of the card
 * @param back The back of the card
 *
 * @returns A new string, "" if the card has no type
 */
char* MakeTag(const char* category, const char* front, const char* back);

/**
 * Gets the flashcards of a .tex file
 *
 * @param cards The list to add the cards to
 * @param texFile The .tex file
 *
 * @warning Stops the program on a malformed card
 */
void ParseTexFile(CardList* cards, const char* texFile);

/**
 * Rewrites the changed cards of a .tex file, for your own editing functions
 *
 * @param cards Every card of the file, in order
 * @param texFile The .tex file
 *
 * @note Unchanged cards and everything between cards stay exactly as they were
 * @warning A comment inside a rewritten card is lost
 */
void SaveTexFile(const CardList* cards, const char* texFile);

#pragma endregion
