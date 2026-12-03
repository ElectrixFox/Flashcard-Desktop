#include "Flashcards.h"

static unsigned int glob_id = 0;

static std::map<std::string, Flashcard_Types> type_lookup =   // maps a type label to its enum value
    {
    {"Definition", FLASHCARD_TYPE_DEFINITION},
    {"Theorem", FLASHCARD_TYPE_THEOREM}
    };

static std::string getTypeLabel(Flashcard_Types type)
{
for (std::map<std::string, Flashcard_Types>::const_iterator it = type_lookup.begin(); it != type_lookup.end(); it++)   // go through every entry in the table
    if (it->second == type)   // this entry maps to the wanted type
        return it->first;   // return its label

return "";   // no label is known for this type
}

static Flashcard_Types getLabelType(std::string type)
{
for (std::map<std::string, Flashcard_Types>::const_iterator it = type_lookup.begin(); it != type_lookup.end(); it++)    // go through every entry in the table
    if (it->first == type)  // this entry maps to the wanted type
        return it->second;  // return its type

return Flashcard_Types::FLASHCARD_TYPE_COUNT;
}

Flashcard::Flashcard()
{
card_id = glob_id++;
}

Flashcard::Flashcard(CardContents cardconts)
    : contents(cardconts)
{
card_id = glob_id++;
}
    
Flashcard::~Flashcard()
{

}

void Flashcard::OutputCardContents()
{
std::cout << contents.question << std::endl;
std::cout << contents.answer << std::endl;
}

void Flashcard::OutputCardType()
{
std::cout << getTypeLabel(contents.type) << std::endl;
}

FlashcardManager::FlashcardManager()
{

}

FlashcardManager::~FlashcardManager()
{

}

std::vector<Flashcard> CreateFlashcards(std::vector<CardContents> inpquestions)
{
std::vector<Flashcard> flashcards;

for(CardContents question : inpquestions)
    flashcards.push_back((Flashcard)question);

return flashcards;
}

std::vector<Flashcard> ReadFlashcardsFromFile(const char* filename)
{
std::vector<std::string> rawlines = ReadLinesFromFile(filename);   // read the data from the file

std::vector<std::string> questions;   // the questions, index is the card id
std::vector<std::string> answers;   // the answers, index is the card id
unsigned int curid = 0;   // id of the question or answer the last line belonged to
int curisq = -1;   // 1 if the last line was a question, 0 if an answer, -1 if none yet

for (std::string line : rawlines)   // go through every line in the file
    {
    if (line.empty())   // skip blank lines
        continue;

    size_t idlen = line.find_first_not_of("0123456789");   // length of the id at the start of the line (finds the first non-digit character)

    int isnewline = (idlen != std::string::npos) && (idlen > 0) && (line.size() > idlen + 1) && (line[idlen + 1] == ':') && (line[idlen] == 'Q' || line[idlen] == 'A');   // starts with "<id>Q:" or "<id>A:"

    if (isnewline)
        {
        curid = (unsigned int)std::stoul(line.substr(0, idlen));   // get the id from the start of the line
        curisq = line[idlen] == 'Q';   // remember if this is a question or an answer

        std::string text = line.substr(idlen + 2);   // the text after "Q:" or "A:"
        if (!text.empty() && text[0] == ' ')   // drop the space after the colon
            text.erase(0, 1);

        if (curid >= questions.size())   // make room for this id in both arrays
            {
            questions.resize(curid + 1);
            answers.resize(curid + 1);
            }

        if (curisq)
            questions[curid] = text;   // store the question at its id
        else
            answers[curid] = text;   // store the answer at its id
        }
    else if (curisq != -1)   // no id, so this is a continuation of the last question or answer
        {
        if (curisq)
            questions[curid] += "\n" + line;
        else
            answers[curid] += "\n" + line;
        }
    }

std::vector<Flashcard> flashcards;   // the flashcards
for (unsigned int id = 0; id < questions.size(); id++)   // go through every id
    {
    if (questions[id].empty() || answers[id].empty())   // skip ids missing a question or an answer
        continue;

    CardContents cardconts = {questions[id], answers[id]};   // create a CardContents struct
    cardconts.type = FindCardType(cardconts);   // set the card type from the label at the start of the question
    if (cardconts.type != FLASHCARD_TYPE_COUNT)   // a known type label is on the question, so remove it
        {
        cardconts.question.erase(0, cardconts.question.find(':') + 1);   // remove the label and the colon after it
        if (!cardconts.question.empty() && cardconts.question[0] == ' ')   // drop the space after the colon
            cardconts.question.erase(0, 1);
        }
    flashcards.push_back(Flashcard(id, cardconts));   // create a Flashcard with this id and add it to the vector
    }

return flashcards;
}

Flashcard_Types FindCardType(CardContents card)
{
size_t colon = card.question.find(':');   // end of the type label

if (colon == std::string::npos)
    return FLASHCARD_TYPE_COUNT;

std::string label = card.question.substr(0, colon);   // the label before the colon

return getLabelType(label);
}