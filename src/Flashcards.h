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

    private:
    unsigned int card_id;
    
    CardContents contents;
    char* data;
    };

std::vector<Flashcard> CreateFlashcards(std::vector<CardContents> inpquestions);
std::vector<Flashcard> ReadFlashcardsFromFile(const char* filename);
std::vector<Flashcard> ReadFlashcardsFromTexFile(const char* filename);
Flashcard_Types FindCardType(CardContents card);

class FlashcardManager
    {
    public:
        FlashcardManager();
        ~FlashcardManager();


    private:
        std::vector<Flashcard> flashcards;
    
    };
