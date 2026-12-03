#include <iostream>
#include <fstream>
#include <vector>

void WriteToFile(const std::string filename, const std::string data);
void WriteLinesToFile(const std::string filename, const std::vector<std::string> lines);

const std::string ReadFromFile(const std::string filename);
const std::string ReadFromFile(const char* filename);

const std::vector<std::string> ReadLinesFromFile(const std::string filename);
const std::vector<std::string> ReadLinesFromFile(const char* filename);