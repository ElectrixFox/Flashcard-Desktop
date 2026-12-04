#include "FileHandler.h"
#include <map>
#include <cctype>

enum Flashcard_Types
    {
    FLASHCARD_TYPE_DEFINITION,
    FLASHCARD_TYPE_THEOREM,
    FLASHCARD_TYPE_LEMMA,
    FLASHCARD_TYPE_PROPOSITION,
    FLASHCARD_TYPE_COROLLARY,
    FLASHCARD_TYPE_REMARK,
    FLASHCARD_TYPE_EXAMPLE,
    FLASHCARD_TYPE_PROBLEM,
    FLASHCARD_TYPE_METHOD,
    FLASHCARD_TYPE_OUTLINE,
    FLASHCARD_TYPE_SOLUTION,
    FLASHCARD_TYPE_PROOF,
    FLASHCARD_TYPE_CLAIM,
    FLASHCARD_TYPE_CONJECTURE,
    FLASHCARD_TYPE_AXIOM,
    FLASHCARD_TYPE_COUNT
    };

enum Flashcard_Equivalencies
    {
    FLASHCARD_FRONT = 0b100,
    FLASHCARD_BACK = 0b010,
    FLASHCARD_TYPE = 0b001
    };

struct CardContents
    {
    std::string question;
    std::string answer;
    Flashcard_Types type = Flashcard_Types::FLASHCARD_TYPE_COUNT;
    };

class Flashcard
    {
    public:
    Flashcard();
    Flashcard(CardContents cardconts);
    Flashcard(unsigned int id, CardContents cardconts)
        : card_id(id), contents(cardconts) {}
    
    ~Flashcard();

    CardContents GetCardContents() { return contents; }
    unsigned int GetCardID() { return card_id; }

    void OutputCardContents();
    void OutputCardType();
    void OutputCardID();

    /**
     * Copies the ID and contents of another flashcard into this one.
     * @param other the flashcard to copy from
     * @returns a reference to this flashcard
     * @note the ID is copied too, so both cards end up with the same ID
     */
    Flashcard& operator=(const Flashcard& other);

    /**
     * Checks if two flashcards have the same question, answer and type.
     * @param other the flashcard to compare with
     * @returns 1 if the contents match, 0 otherwise
     * @note the card ID is ignored, so cards read from different files can match
     */
    int operator==(const Flashcard& other) const;

    

    int cardCompare(const Flashcard& other) const;
    private:

    unsigned int card_id;
    
    CardContents contents;
    char* data;
    };

Flashcard_Types FindCardType(CardContents card);

std::vector<Flashcard> CreateFlashcards(std::vector<CardContents> inpquestions);
std::vector<Flashcard> ReadFlashcardsFromFile(const char* filename);
std::vector<Flashcard> ReadFlashcardsFromTexFile(const char* filename);

std::vector<Flashcard> WriteFlashcardsToFile(const char* filename, std::vector<Flashcard> flashcards);

void AddNewFlashcards(std::vector<Flashcard>& flashcards, const std::vector<Flashcard> new_cards);

void UpdateFlashcards(std::vector<Flashcard>& flashcards, const std::vector<Flashcard> new_cards, unsigned int flags = 0);


class FlashcardManager
    {
    public:
        FlashcardManager();
        ~FlashcardManager();


    private:
        std::vector<Flashcard> flashcards;
    
    };
