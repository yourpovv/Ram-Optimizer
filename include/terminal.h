#pragma once

#include <chrono>

namespace optimizer {

void openConsoleIfMissing();
void configureConsole();
void showApplicationIdentity();
int getTerminalWidth();
void clearScreen();
void printSpaces(int spaceCount);
int countTextWidth(const char* text);
bool keyPressedWithin(std::chrono::milliseconds duration);
void discardPendingKeys();

}
