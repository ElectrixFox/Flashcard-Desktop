#pragma once
#include "system.h"

// the shared text format, used for every file passed to and from python and for
// the snapshot

struct Value    // one named value in a text file
    {
    char* name;
    char* data;
    unsigned int len;    // in bytes
    };

struct Record    // deck, notetype, note, card, page ...
    {
    char* type;

    // value stuff
    Value* vals;
    unsigned int cnt;
    unsigned int cap;
    };

struct RecordList
    {
    Record* items;
    unsigned int cnt;
    unsigned int cap;
    };

#pragma region Records

/**
 * Sets up an empty record
 *
 * @param rec The record
 * @param type The type of the record
 */
void InitRecord(Record* rec, const char* type);

/**
 * Adds a named value to the end of a record
 *
 * @param rec The record
 * @param name The name of the value
 * @param data The text of the value
 */
void AddValue(Record* rec, const char* name, const char* data);

/**
 * Gets a value by its name
 *
 * @param rec The record
 * @param name The name to look for
 * @param nth Which match to get, counting from 0
 *
 * @returns The value, or NULL if there is none
 */
Value* findValue(const Record* rec, const char* name, unsigned int nth);

/**
 * Gets the text of the first value with a name
 *
 * @param rec The record
 * @param name The name to look for
 *
 * @returns The text, or NULL if there is none
 */
const char* getValueText(const Record* rec, const char* name);

/**
 * Replaces the text of a value
 *
 * @param val The value
 * @param data The new text
 */
void SetValue(Value* val, const char* data);

/**
 * Adds a record to the end of a list
 *
 * @param list The list
 * @param rec The record
 *
 * @note The list takes over the record's memory
 */
void AppendRecord(RecordList* list, const Record* rec);

/**
 * Frees a record and takes it out of a list
 *
 * @param list The list
 * @param idx The position of the record
 *
 * @warning Pointers to later records no longer point to the same records
 */
void RemoveRecord(RecordList* list, unsigned int idx);

/**
 * Frees a record's memory
 *
 * @param rec The record
 */
void FreeRecord(Record* rec);

/**
 * Frees every record of a list and the list itself
 *
 * @param list The list
 */
void FreeRecords(RecordList* list);

#pragma endregion

#pragma region Files

/**
 * Gets the records of a file
 *
 * @param recs The list to add the records to
 * @param file The file
 *
 * @returns 1 if it worked, 0 if the file is unreadable or damaged
 */
int ReadRecords(RecordList* recs, const char* file);

/**
 * Writes records to a file
 *
 * @param recs The records
 * @param file The file
 */
void WriteRecords(const RecordList* recs, const char* file);

#pragma endregion
