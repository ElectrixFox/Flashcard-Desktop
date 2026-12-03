#include <iostream>
#include <fstream>
#include <vector>

void WriteToFile(const std::string filename, const std::string data);

const std::string ReadFromFile(const std::string filename);
const std::string ReadFromFile(const char* filename);

const std::vector<std::string> ReadLinesFromFile(const std::string filename);
const std::vector<std::string> ReadLinesFromFile(const char* filename);