#include "Flashcards.h"

static unsigned int glob_id = 0;

static std::map<std::string, Flashcard_Types> type_lookup =   // maps a lowercase type label to its enum value
    {
    {"Definition", FLASHCARD_TYPE_DEFINITION},
    {"Theorem", FLASHCARD_TYPE_THEOREM},
    {"Lemma", FLASHCARD_TYPE_LEMMA},
    {"Proposition", FLASHCARD_TYPE_PROPOSITION},
    {"Corollary", FLASHCARD_TYPE_COROLLARY},
    {"Remark", FLASHCARD_TYPE_REMARK},
    {"Example", FLASHCARD_TYPE_EXAMPLE},
    {"Problem", FLASHCARD_TYPE_PROBLEM},
    {"Method", FLASHCARD_TYPE_METHOD},
    {"Outline", FLASHCARD_TYPE_OUTLINE},
    {"Solution", FLASHCARD_TYPE_SOLUTION},
    {"Proof", FLASHCARD_TYPE_PROOF},
    {"Claim", FLASHCARD_TYPE_CLAIM},
    {"Conjecture", FLASHCARD_TYPE_CONJECTURE},
    {"Axiom", FLASHCARD_TYPE_AXIOM}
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

void Flashcard::OutputCardID()
{
std::cout << card_id << std::endl;
}

Flashcard& Flashcard::operator=(const Flashcard& other)
{
if(this == &other)   // copying onto itself does nothing
    return *this;

card_id = other.card_id;
contents = other.contents;

return *this;
}

int Flashcard::operator==(const Flashcard& other) const
{
return contents.type == other.contents.type && contents.question == other.contents.question && contents.answer == other.contents.answer;
}

int Flashcard::cardCompare(const Flashcard& other) const
{
// front | back | type
int res = 0b000;

res |= ((contents.question == other.contents.question) << 2);   // checking the front
res |= ((contents.answer == other.contents.answer) << 1);   // checking the back
res |= ((contents.type == other.contents.type));    // checking the type

return res;
}

Flashcard_Types FindCardType(CardContents card)
{
size_t colon = card.question.find(':');   // end of the type label

if (colon == std::string::npos)
    return FLASHCARD_TYPE_COUNT;

std::string label = card.question.substr(0, colon);   // the label before the colon

return getLabelType(label);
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

static std::string trimWhitespace(const std::string& str)   // removes spaces, tabs and line breaks from both ends
{
size_t first = str.find_first_not_of(" \t\r\n");   // first character that is not whitespace
if (first == std::string::npos)   // the string is all whitespace
    return "";

size_t last = str.find_last_not_of(" \t\r\n");   // last character that is not whitespace
return str.substr(first, last - first + 1);
}

std::vector<Flashcard> ReadFlashcardsFromTexFile(const char* filename)
{
std::vector<std::string> rawlines = ReadLinesFromFile(filename);   // read the data from the file

std::string text;   // the whole file as one string, so a flashcard can span several lines
for (std::string line : rawlines)   // go through every line in the file
    {
    if (!line.empty() && line.back() == '\r')   // drop the carriage return from CRLF line endings
        line.pop_back();
    text += line + "\n";   // add the line back with a plain newline
    }

const std::string beginTag = "\\begin{flashcard}";   // marks the start of a flashcard
const std::string endTag = "\\end{flashcard}";   // marks the end of a flashcard

std::vector<Flashcard> flashcards;   // the flashcards
size_t pos = 0;   // where to look for the next flashcard
while ((pos = text.find(beginTag, pos)) != std::string::npos)   // find the start of each flashcard
    {
    size_t bodystart = pos + beginTag.size();   // the text straight after \begin{flashcard}
    size_t endpos = text.find(endTag, bodystart);   // the matching \end{flashcard}
    if (endpos == std::string::npos)   // there is no end, so stop reading
        break;

    std::string body = text.substr(bodystart, endpos - bodystart);   // everything inside the flashcard environment
    pos = endpos + endTag.size();   // carry on searching after this flashcard

    CardContents cardconts;   // the contents of this flashcard
    size_t i = body.find_first_not_of(" \t\r\n");   // skip the whitespace after \begin{flashcard}
    if (i != std::string::npos && body[i] == '[')   // a type label in square brackets comes first
        {
        size_t labelend = body.find(']', i);   // end of the type label
        if (labelend == std::string::npos)   // no closing bracket, so skip this flashcard
            continue;

        cardconts.type = getLabelType(trimWhitespace(body.substr(i + 1, labelend - i - 1)));   // unknown labels give FLASHCARD_TYPE_COUNT
        i = labelend + 1;   // carry on after the closing bracket
        }

    size_t open = body.find_first_not_of(" \t\r\n", i);   // the question's opening curly brace, skipping whitespace
    if (open == std::string::npos || body[open] != '{')   // the question must be in curly braces
        continue;

    int depth = 0;   // how many curly braces deep we are
    size_t close = open;   // the matching closing curly brace
    for (; close < body.size(); close++)   // find the matching brace, allowing nested braces
        {
        if (body[close] == '{')
            depth++;
        else if (body[close] == '}')
            depth--;

        if (depth == 0)
            break;
        }

    if (close >= body.size())   // no matching closing brace, so skip this flashcard
        continue;

    cardconts.question = trimWhitespace(body.substr(open + 1, close - open - 1));   // the text inside the curly braces
    cardconts.answer = trimWhitespace(body.substr(close + 1));   // the rest of the flashcard
    flashcards.push_back(Flashcard(cardconts));   // create a Flashcard and add it to the vector
    }

return flashcards;
}

std::vector<Flashcard> WriteFlashcardsToFile(const char* filename, std::vector<Flashcard> flashcards)
{
std::vector<std::string> lines;   // the lines to write, two per flashcard

for (Flashcard card : flashcards)   // go through every flashcard
    {
    CardContents cardconts = card.GetCardContents();   // the question, answer and type of this card
    std::string id = std::to_string(card.GetCardID());   // the id goes at the start of both lines
    std::string label = getTypeLabel(cardconts.type);   // the type label, empty if the card has no known type

    if(label.empty())   // no type, so the question is written on its own
        lines.push_back(id + "Q: " + cardconts.question);
    else
        lines.push_back(id + "Q: " + label + ": " + cardconts.question);   // label goes before the question, as the reader expects
    lines.push_back(id + "A: " + cardconts.answer);   // the answer on the line after
    }

WriteLinesToFile(filename, lines);   // write each line to the file
return flashcards;   // hand the flashcards back
}

void AddNewFlashcards(std::vector<Flashcard>& flashcards, const std::vector<Flashcard> new_cards)
{
const std::vector<Flashcard> oldcards = flashcards;

for(Flashcard ncard : new_cards)
    {
    static int count = 0;
    int new_card = 1;

    for(Flashcard card : oldcards)
        if(card == ncard)
            new_card = 0;
    
    if(new_card)
        {
        std::cout << "New card: " << ++count << std::endl;
        flashcards.push_back(ncard);
        }
    }
}

void UpdateFlashcards(std::vector<Flashcard>& flashcards, const std::vector<Flashcard> new_cards, unsigned int flags)
{
const std::vector<Flashcard> oldcards = flashcards;

for(Flashcard ncard : new_cards)
    {
    static int count = 0;
    int new_card = 1;

    for(Flashcard card : oldcards)
        {
        unsigned int comp = card.cardCompare(ncard);

        if(card == ncard)
            {
            new_card = 0;
            break;
            }
        else if(comp & Flashcard_Equivalencies::FLASHCARD_FRONT)
            {
            std::cout << "Front different: " << card.GetCardID() << " - " << ncard.GetCardID() << std::endl;
            new_card = 0;
            }
        else if(comp & Flashcard_Equivalencies::FLASHCARD_BACK)
            {
            std::cout << "Back different: " << card.GetCardID() << " - " << ncard.GetCardID() << std::endl;
            new_card = 0;
            }
        }
    
    if(new_card)
        {
        std::cout << "New card: " << ++count << std::endl;
        flashcards.push_back(ncard);
        }
    }
}
