#pragma once
#include "compare.h"
#include "records.h"
#include "tex.h"

struct Deck
    {
    Record info;    // deck id and name

    // contents
    RecordList note_types;
    RecordList notes;
    };

#pragma region Deck file

/**
 * Gets the deck stored in a deck file
 *
 * @param deck An empty deck to fill
 * @param file The deck file
 *
 * @warning Stops the program if the file is damaged or a note type is unexpected
 */
void LoadDeck(Deck* deck, const char* file);

/**
 * Writes a deck to a deck file
 *
 * @param deck The deck
 * @param file The deck file
 */
void SaveDeck(const Deck* deck, const char* file);

/**
 * Frees a deck's records
 *
 * @param deck The deck
 */
void FreeDeck(Deck* deck);

/**
 * Gets the note with a GUID
 *
 * @param deck The deck
 * @param guid The GUID to look for
 *
 * @returns The note, or NULL if there is none
 *
 * @warning Adding or removing notes can make the pointer invalid
 */
Record* findByGuid(const Deck* deck, const char* guid);

#pragma endregion

#pragma region Snapshot

/**
 * Writes the snapshot of a run
 *
 * @param newCards The cards of the new .tex
 * @param oldCards The cards of the last run, or NULL
 * @param file The snapshot file
 */
void SaveSnapshot(const CardList* newCards, const CardList* oldCards, const char* file);

/**
 * Gets the cards stored in a snapshot
 *
 * @param cards The list to add the cards to
 * @param file The snapshot file
 *
 * @warning Stops the program if the snapshot is damaged
 */
void LoadSnapshot(CardList* cards, const char* file);

/**
 * Gets the cards of the last confirmed run and finds each one in the deck
 *
 * @param cards The list to add the cards to
 * @param snapshotFile The snapshot file
 * @param deck The saved deck
 *
 * @warning Stops the program if a tracked note is missing
 */
void OpenLastDeck(CardList* cards, const char* snapshotFile, const Deck* deck);

#pragma endregion

#pragma region Notes

/**
 * Gets a GUID for each approved new card that has none
 *
 * @param newCards The cards of the new .tex
 * @param oldCards The cards of the last run
 * @param deck The saved deck
 * @param workFolder A folder for temporary files
 */
void AssignGuids(CardList* newCards, const CardList* oldCards, const Deck* deck, const char* workFolder);

/**
 * Gives each card the pictures of its two PDF pages
 *
 * @param cards The cards, in .tex order
 * @param folder The folder of rendered pictures
 *
 * @warning Stops the program if there are not two pages for every card
 */
void LinkPagesToCards(CardList* cards, const char* folder);

/**
 * Adds and updates notes in the deck and writes them to an update file
 *
 * @param cards The cards of the new .tex
 * @param deck The deck, which is changed
 * @param pictureFolder The folder of rendered pictures
 * @param changesFile Where to write the notes for python
 * @param newApkgFile The update file to write
 *
 * @returns The number of notes written
 *
 * @note No update file is written if nothing changed
 */
unsigned int SaveapkgFile(const CardList* cards, Deck* deck, const char* pictureFolder, const char* changesFile,
                          const char* newApkgFile);

/**
 * Writes the list of notes to delete and takes them out of the deck
 *
 * @param oldCards The cards of the last run
 * @param deck The deck, which is changed
 * @param file The delete list
 *
 * @returns The number of notes listed
 */
unsigned int SaveDeleteList(const CardList* oldCards, Deck* deck, const char* file);

#pragma endregion
