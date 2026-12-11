// The port's version (stop 79): the first line of payload.txt next to the game ("version 0.1.1", written by
// scripts\make_payload.ps1). Empty in a developer build, which has no payload.
#pragma once
#include <filesystem>
#include <fstream>
#include <string>

inline std::string docVersion(const std::filesystem::path &gameFolder)
{
    std::ifstream in(gameFolder / "payload.txt");
    std::string word, number;
    if (in >> word >> number && word == "version")
        return number;
    return {};
}
