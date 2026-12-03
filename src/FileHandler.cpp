#include "FileHandler.h"

void WriteToFile(const std::string filename, const std::string data)
{
std::fstream file;  // the file
file.open(filename, std::ios::out); // open the file in write mode

if(!file.is_open())  // check if the file is open if not then return
    return;

file << data;   // write the data to the file
file.close();   // close the file
}

void WriteLinesToFile(const std::string filename, const std::vector<std::string> lines)
{
std::fstream file;  // the file
file.open(filename, std::ios::out); // open the file in write mode

if(!file.is_open())  // check if the file is open if not then return
    return;

for(std::string line : lines)
    file << (line + "\n");   // write the data to the file

file.close();   // close the file
}

const std::string ReadFromFile(const std::string filename)
{
std::fstream file;  // the file
file.open(filename, std::ios::in); // open the file in read mode
if(!file.is_open())  // check if the file is open if not then return
    return {};

std::string data;  // the data
while(!file.eof())  // read the data from the file
    {
    std::string line;   // the line
    std::getline(file, line);   // get the line
    data += line;   // add the line to the data
    }
file.close();   // close the file
return data;   // return the data
}

const std::vector<std::string> ReadLinesFromFile(const std::string filename)
{
std::fstream file;  // the file
file.open(filename, std::ios::in); // open the file in read mode
if(!file.is_open())  // check if the file is open if not then return
    return {};

std::vector<std::string> lines;  // the lines
while(!file.eof())  // read the lines from the file
    {
    std::string line;   // the line
    std::getline(file, line);   // get the line
    lines.push_back(line);   // add the line to the lines
    }

file.close();   // close the file

return lines;
}

const std::string ReadFromFile(const char* filename) { return ReadFromFile((std::string)filename); }
const std::vector<std::string> ReadLinesFromFile(const char* filename) { return ReadLinesFromFile((std::string)filename); }