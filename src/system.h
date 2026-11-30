#pragma once
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <filesystem>

#include <windows.h>

// all text and all file paths are UTF-8

struct Text    // a growing string
    {
    char* data;
    unsigned int len;
    unsigned int cap;
    };

/** Path of the Anki collection. It must be checked on each computer. */
extern const char* COLLECTION_PATH;

#pragma region Errors

/**
 * Prints an error, deletes the work folder and stops the program
 *
 * @param format A printf format for the message
 */
[[noreturn]] void Fail(const char* format, ...);

#pragma endregion

#pragma region Memory

/**
 * Gets a new block of zeroed memory
 *
 * @param size The number of bytes
 *
 * @returns The block, never NULL
 */
void* Allocate(unsigned int size);

/**
 * Gets a resized copy of a block of memory
 *
 * @param memory The old block, or NULL
 * @param size The new number of bytes
 *
 * @returns The new block, never NULL
 */
void* Reallocate(void* memory, unsigned int size);

#pragma endregion

#pragma region Strings

/**
 * Gets a new copy of a string
 *
 * @param text The string to copy
 *
 * @returns The copy
 */
char* Copy(const char* text);

/**
 * Gets a new string made from part of another
 *
 * @param start The first character to copy
 * @param len The number of characters
 *
 * @returns The new string
 */
char* CopyRange(const char* start, unsigned int len);

/**
 * Gets a new string built from a printf format
 *
 * @param format The printf format
 *
 * @returns The new string
 */
char* Format(const char* format, ...);

/**
 * Replaces a string with a copy of another, freeing the old one
 *
 * @param target The string to replace
 * @param text The new value, which may be the old string
 */
void SetString(char** target, const char* text);

/**
 * Adds bytes to the end of a growing string
 *
 * @param text The growing string
 * @param data The bytes to add
 * @param len The number of bytes
 *
 * @note The result always ends with a NUL that len does not count
 */
void Append(Text* text, const char* data, unsigned int len);

/**
 * Adds a string to the end of a growing string
 *
 * @param text The growing string
 * @param data The string to add
 */
void AppendString(Text* text, const char* data);

/**
 * Gets a string with each run of spaces and line endings made one space and the
 * ends trimmed
 *
 * @param text The string to clean
 *
 * @returns A new string
 */
char* Clean(const char* text);

/**
 * Checks if a character is a space or part of a line ending
 *
 * @param c The character
 */
int isSpace(char c);

/**
 * Gets a UTF-16 copy of a UTF-8 string, for Windows functions
 *
 * @param text The UTF-8 string
 *
 * @returns A new wide string
 */
wchar_t* Widen(const char* text);

/**
 * Gets a UTF-8 copy of a UTF-16 string
 *
 * @param text The wide string
 *
 * @returns A new string
 */
char* Narrow(const wchar_t* text);

/**
 * Checks if some bytes are valid UTF-8
 *
 * @param data The bytes
 * @param len The number of bytes
 */
int isValidUtf8(const char* data, unsigned int len);

/**
 * Checks if a string ends with another, ignoring case
 *
 * @param text The string to look in
 * @param ending The ending to look for
 */
int endsWith(const char* text, const char* ending);

#pragma endregion

#pragma region Files

/**
 * Checks if a file exists
 *
 * @param path The file
 *
 * @note A folder does not count
 */
int isFile(const char* path);

/**
 * Checks if one file was written before another
 *
 * @param path The file that may be older
 * @param than The file to compare with
 */
int isOlder(const char* path, const char* than);

/**
 * Gets the contents of a file
 *
 * @param path The file
 * @param len Set to the number of bytes read
 *
 * @returns The contents, or NULL if the file cannot be read
 */
char* ReadWholeFile(const char* path, unsigned int* len);

/**
 * Writes a file through a temporary file, so a failure leaves nothing half done
 *
 * @param path The file
 * @param data The bytes to write
 * @param len The number of bytes
 */
void WriteWholeFile(const char* path, const char* data, unsigned int len);

/**
 * Renames a file, replacing any file already there
 *
 * @param from The file to rename
 * @param to The new name
 */
void MoveOver(const char* from, const char* to);

/**
 * Deletes a file if it is there
 *
 * @param path The file
 */
void RemoveFile(const char* path);

#pragma endregion

#pragma region Python

/**
 * Makes a new, empty work folder
 *
 * @returns The path of the folder
 *
 * @warning Anything left in an old work folder is deleted
 */
char* PrepareWorkFolder(void);

/** Deletes the work folder if this run made one */
void RemoveWorkFolder(void);

/**
 * Runs anki_tool.py and waits for it, stopping the program if it fails
 *
 * @param cnt The number of arguments
 * @param args The arguments for the script
 */
void RunPython(int cnt, const char* const* args);

#pragma endregion

#pragma region Questions

/**
 * Gets a yes or no answer from the user
 *
 * @param question The question to ask
 *
 * @returns 1 for yes, 0 for no
 */
int AskYesNo(const char* question);

/**
 * Gets a numbered choice from the user
 *
 * @param question The question to ask
 * @param highest The largest number allowed
 *
 * @returns A number from 0 to highest
 */
unsigned int AskChoice(const char* question, unsigned int highest);

#pragma endregion
