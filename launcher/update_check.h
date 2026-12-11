// The launcher's update check, the parts without a window (stop 79, installer plan step 4): reads GitHub's answer about
// the port's releases and decides whether there is a newer one. doc_launcher.cpp asks, shows and installs.
#pragma once

#include <string>
#include <vector>

namespace update
{
    struct Release
    {
        std::string version; // "0.1.2" (the tag without its v)
        std::string notes;   // what is new, as plain text
        std::string url;     // the installer, DoC-Recomp-Setup-<version>.exe
        std::string file;
        std::string sha256;  // published by GitHub for the file, lower case
        unsigned long long size = 0;
    };

    // "0.1.10" against "v0.1.2": below 0, 0, above 0. Text after the numbers ("-alpha") is left out of it.
    int compareVersions(const std::string &a, const std::string &b);

    // The newest published release that has an installer with a checksum, from the answer of
    // https://api.github.com/repos/<owner>/<repo>/releases (pre-releases count: the port has nothing else yet).
    // False when there is none or the answer cannot be read.
    bool newestRelease(const std::string &json, Release &out);

    // The part of a release page under its "What is new" heading (the whole text without one), as plain text of at
    // most maxChars characters.
    std::string whatIsNew(const std::string &markdown, size_t maxChars);
}
