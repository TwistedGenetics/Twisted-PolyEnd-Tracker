#pragma once
struct Popups { std::string a, b; void show(int, const char* x, const char* y = "") { a = x; b = y; } void showInfoPopup(const char* x, const char* y) { a = x; b = y; } void hideInfoPopup() {} };
extern Popups mtPopups;
