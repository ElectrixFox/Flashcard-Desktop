#pragma once
#include "tex.h"

#pragma region Cards

/**
 * Checks if an edited card shares neither text with the card it took over
 *
 * @param newCard The new card
 *
 * @warning newCard must have a previous card
 */
int isReplacement(const Card* newCard);

/**
 * Prints a card's category, front and back
 *
 * @param label A word or number to print before the card
 * @param crd The card
 */
void ShowCard(const char* label, const Card* crd);

#pragma endregion

#pragma region Comparing

/**
 * Works out which new card is which old card, asking when it is unclear
 *
 * @param oldCards The cards of the last confirmed run
 * @param newCards The cards of the new .tex
 *
 * @warning The new cards keep pointers into oldCards, so it must not change size
 */
void CompareCards(CardList* oldCards, CardList* newCards);

/**
 * Prints the change list and asks about each edit and new card
 *
 * @param newCards The compared cards of the new .tex
 */
void AskApprovals(CardList* newCards);

/**
 * Asks whether each newly removed card should be deleted
 *
 * @param oldCards The compared cards of the last run
 */
void AskRemovals(CardList* oldCards);

#pragma endregion
