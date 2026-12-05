#include "carrier.h"

#include <string.h>

bool carrier_valid(const char *text)
{
    if (text == NULL || text[0] != '/' || strlen(text) != 8) return false;
    for (int i = 1; i < 8; i++) {
        char ch = text[i];
        int digit = ch >= '0' && ch <= '9';
        int upper = ch >= 'A' && ch <= 'Z';
        int mark = ch == '.' || ch == '+' || ch == '-';
        if (!digit && !upper && !mark) return false;
    }
    return true;
}

const char *code39_pattern(char symbol)
{
    switch (symbol) {
    case '0': return "nnnwwnwnn";
    case '1': return "wnnwnnnnw";
    case '2': return "nnwwnnnnw";
    case '3': return "wnwwnnnnn";
    case '4': return "nnnwwnnnw";
    case '5': return "wnnwwnnnn";
    case '6': return "nnwwwnnnn";
    case '7': return "nnnwnnwnw";
    case '8': return "wnnwnnwnn";
    case '9': return "nnwwnnwnn";
    case 'A': return "wnnnnwnnw";
    case 'B': return "nnwnnwnnw";
    case 'C': return "wnwnnwnnn";
    case 'D': return "nnnnwwnnw";
    case 'E': return "wnnnwwnnn";
    case 'F': return "nnwnwwnnn";
    case 'G': return "nnnnnwwnw";
    case 'H': return "wnnnnwwnn";
    case 'I': return "nnwnnwwnn";
    case 'J': return "nnnnwwwnn";
    case 'K': return "wnnnnnnww";
    case 'L': return "nnwnnnnww";
    case 'M': return "wnwnnnnwn";
    case 'N': return "nnnnwnnww";
    case 'O': return "wnnnwnnwn";
    case 'P': return "nnwnwnnwn";
    case 'Q': return "nnnnnnwww";
    case 'R': return "wnnnnnwwn";
    case 'S': return "nnwnnnwwn";
    case 'T': return "nnnnwnwwn";
    case 'U': return "wwnnnnnnw";
    case 'V': return "nwwnnnnnw";
    case 'W': return "wwwnnnnnn";
    case 'X': return "nwnnwnnnw";
    case 'Y': return "wwnnwnnnn";
    case 'Z': return "nwwnwnnnn";
    case '-': return "nwnnnnwnw";
    case '.': return "wwnnnnwnn";
    case ' ': return "nwwnnnwnn";
    case '+': return "nwnnnwnnw";
    case '/': return "nwnwnnnwn";
    case '%': return "nnnwnwnnw";
    case '*': return "nwnnwnwnn";
    default: return NULL;
    }
}

int code39_units(const char *text)
{
    if (text == NULL) return 0;
    int symbols = 0;
    for (const char *p = text; *p; p++) {
        if (code39_pattern(*p) == NULL) return 0;
        symbols++;
    }
    symbols += 2;
    if (symbols <= 0) return 0;
    return symbols * 13 + (symbols - 1);
}
