#include "Flashcards.h"


void CreateandWriteTest()
{
std::vector<CardContents> testqs =
    {
    {
    "Definition: Principal ideal",
    R"(Let $R$ be a ring.
    An ideal $I \subset R$ is principal if there exists $a \in R$ such that
    \[
    I = (a) = \{ar \mid r \in R\}.
    \])"
    },
    {
    "Definition: PID",
    R"(An integral domain $R$ is called a \textbf{PID} if every ideal $I \subset R$ is principal.)"
    },

    {
    "Theorem: Gauss' lemma",
    R"($f(x) \in \Z[x]$ monic,
    suppose $f(x) = g(x)h(x)$ with $g, h \in \Q[x]$ monic.
    Then $g, h \in \Z[x]$.)"
    },

    {
    "Theorem: Lagrange's theorem",
    R"(Let $G$ be a finite group and $H \subset G$ a subgroup.
    Then $|H| \mid |G|$.)"
    },

    {
    "Theorem: Fermat's little theorem",
    R"($p$ prime and let $a \in \Z$ such that $p \nmid a$.
    Then
    \[
    a ^ {p - 1} \equiv 1\pmod{p}.
    \])"
    }
    };


std::vector<Flashcard> flashcards = CreateFlashcards(testqs);
std::vector<std::string> rawcarddata;

for(Flashcard card : flashcards)
    {
    std::cout << "\n";
    card.OutputCardID();
    card.OutputCardContents();
    CardContents content = card.GetCardContents();
    std::string idstr = std::to_string(card.GetCardID());
    std::string rawdata = idstr + "Q: " + (std::string)content.question + '\n' + idstr + "A: " + (std::string)content.answer + '\n';
    rawcarddata.push_back(rawdata);
    }

std::string data;

for(std::string carddata : rawcarddata)
    data += carddata;


WriteToFile("test.txt", data.c_str());
}

void ReadandOutputTest()
{
std::vector<Flashcard> flashcards = ReadFlashcardsFromTexFile("sample.tex");
std::cout << flashcards.size();
for(Flashcard card : flashcards)
    {
    std::cout << "\n";
    card.OutputCardID();
    card.OutputCardType();
    card.OutputCardContents();
    }

}

void ReadWriteTest()
{
std::vector<Flashcard> flashcards = ReadFlashcardsFromTexFile("sample.tex");
std::cout << flashcards.size();
for(Flashcard card : flashcards)
    {
    std::cout << "\n";
    card.OutputCardID();
    card.OutputCardType();
    card.OutputCardContents();
    }

WriteFlashcardsToFile("test2.txt", flashcards);
}

void AddTest()
{
std::vector<Flashcard> flashcards = ReadFlashcardsFromFile("test.txt");
std::vector<Flashcard> new_cards = ReadFlashcardsFromTexFile("sample2.tex");
AddNewFlashcards(flashcards, new_cards);

WriteFlashcardsToFile("test3.txt", flashcards);
}

int main(int argc, char const *argv[])
{
// AddTest();

std::vector<Flashcard> flashcards = ReadFlashcardsFromTexFile("sample.tex");
std::vector<Flashcard> new_cards = ReadFlashcardsFromTexFile("sample3.tex");

for (int i = 0; i < 3; i++)
    {
    // int res = flashcards[i].cardCompare(new_cards[i]);

    UpdateFlashcards(flashcards, new_cards);

    // std::cout << "Test " << i << ": " << res << std::endl;
    }



return 0;
}
