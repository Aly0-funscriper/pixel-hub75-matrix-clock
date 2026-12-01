#pragma once
#include <stdint.h>
static const char LARGE_DIGITS[10][10][7]={{" #### ", "##  ##", "##  ##", "##  ##", "##  ##", "##  ##", "##  ##", "##  ##", "##  ##", " #### "}, {"  ##  ", " ###  ", "####  ", "  ##  ", "  ##  ", "  ##  ", "  ##  ", "  ##  ", "  ##  ", "######"}, {" #### ", "##  ##", "    ##", "    ##", "   ## ", "  ##  ", " ##   ", "##    ", "##    ", "######"}, {" #### ", "##  ##", "    ##", "    ##", "  ### ", "    ##", "    ##", "    ##", "##  ##", " #### "}, {"   ## ", "  ### ", " #### ", "## ## ", "## ## ", "######", "   ## ", "   ## ", "   ## ", "   ## "}, {"######", "##    ", "##    ", "##### ", "    ##", "    ##", "    ##", "    ##", "##  ##", " #### "}, {" #### ", "##  ##", "##    ", "##### ", "##  ##", "##  ##", "##  ##", "##  ##", "##  ##", " #### "}, {"######", "    ##", "    ##", "   ## ", "   ## ", "  ##  ", "  ##  ", "  ##  ", "  ##  ", "  ##  "}, {" #### ", "##  ##", "##  ##", "##  ##", " #### ", "##  ##", "##  ##", "##  ##", "##  ##", " #### "}, {" #### ", "##  ##", "##  ##", "##  ##", "##  ##", " #####", "    ##", "    ##", "##  ##", " #### "}};
static const char SMALL_CHARS[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ/:.- ";
static const uint8_t SMALL_GLYPHS[][5]={{7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},{5,5,7,1,1},{7,4,7,1,7},{7,4,7,5,7},{7,1,2,2,2},{7,5,7,5,7},{7,5,7,1,7},{2,5,7,5,5},{6,5,6,5,6},{3,4,4,4,3},{6,5,5,5,6},{7,4,6,4,7},{7,4,6,4,4},{3,4,5,5,3},{5,5,7,5,5},{7,2,2,2,7},{1,1,1,5,2},{5,5,6,5,5},{4,4,4,4,7},{5,7,5,5,5},{6,5,5,5,5},{7,5,5,5,7},{6,5,6,4,4},{7,5,5,7,3},{6,5,6,5,5},{3,4,2,1,6},{7,2,2,2,2},{5,5,5,5,7},{5,5,5,5,2},{5,5,5,7,5},{5,5,2,5,5},{5,5,2,2,2},{7,1,2,4,7},{1,1,2,4,4},{0,2,0,2,0},{0,0,0,0,2},{0,0,7,0,0},{0,0,0,0,0}};
static const uint8_t SPECIAL_GLYPHS[3][7]={{77,5,17,27,21,17,17},{87,5,17,17,21,27,17},{78,4,9,13,11,9,9}};
static const char* const CAT_SIT[]={".............", "..K...K......", ".KOK.KOK.....", ".KOOKOOK.....", "KOOOOOOOK....", "KOkOOOkOK....", "KOOOPOOOK....", ".KWWWWKWK....", ".KOWWWKWK..KK", ".KOoWWKWK.KOK", ".KOOWWKWKKOK.", ".KOoOOoOOOK..", ".KWKKKKWKK..."};
static const char* const CAT_SIT2[]={".............", "..K...K......", ".KOK.KOK.....", ".KOOKOOK.....", "KOOOOOOOK....", "KOkOOOkOK....", "KOOOPOKWK....", ".KWWWPKWK....", ".KOWWWKWK..KK", ".KOoWWKWK.KOK", ".KOOWWOOKKOK.", ".KOoOOoOOOK..", ".KWKKKKWKK..."};
static const char* const CAT_WASH[]={"....................K.", "...................KOK", "..............KKKK.KOK", ".............KOOOOKKOK", "K.K.........KOoOOoOOK.", "KOKK......KKOOOOOOOOK.", "KOEOKKKKKKOOoOOoOOOK..", "KOOPOOOOOOOOOOOOOWK...", "KWWKWWWWWWKKKKKKWWK...", ".KK.KKKKKKK....KKK...."};
static const char* const CAT_BLINK[]={"..K...K......", ".KOK.KOK.....", ".KOOKOOK.....", "KOOOOOOOK....", "KOEOOOEOK....", "KOOOPOOOK....", ".KWWWWWK.....", "..KOWWOK.....", ".KOOWWOOK..KK", ".KOoWWoOK.KOK", ".KOOWWOOKKOK.", ".KOoOOoOOOK..", ".KWKKKKWKK..."};
static const char* const CAT_SLEEP[]={"......KKKKKK....", "..K.KKOOoOOOKK..", ".KOKOOOOOOoOOOK.", ".KOOOOKOOOOOOOOK", "KOkOkOOKOoOOoOOK", "KOOPOOKWWOOOOOK.", ".KKWWKOOOOOOOKK.", "..KKKKKKKKKKKK.."};
static const uint8_t CAT_PALETTE[]={75,70,40,28,79,250,162,62,111,206,112,36,87,255,244,228,69,40,40,40,80,255,140,160,107,60,34,26};
static const uint32_t ROOFTOP_SKY[]={0x80465c,0x884e74,0x8c5892,0x8a62b0,0x8470cc,0x8084e2};
static const uint32_t GULLS_SKY[]={0xa46056,0xb27466,0xbe8a78,0xcaa28e,0xd4baa6,0xdccebe,0xe2ded4};
static const char* const FISH_SMALL[]={"..BBB.", "Y.BBEB", "YYBBBB", "..BB.."};
static const char* const FISH_BIG[]={"...OOO..", "T.OWOOO.", "TTOWOEOO", "T.OWOOO.", "...OOO.."};
static const char* const QUEST_HERO[]={"...KKKK.....", "..KHHHHK....", ".KHHHHhhK...", ".KhFFFEFK...", ".KRFFFFFK...", ".RRKKKKKGWWW", "RRKBBBBFKK..", "RRKBBBBBK...", ".RKbBBBbK...", "..KBBKBBK...", "..KTK.KTK...", "..KK...KK..."};
static const char* const QUEST_STEP[]={"............", "...KKKK..W..", "..KHHHHK.W..", ".KHHHHhhKW..", ".KhFFFEFKW..", ".KRFFFFFKG..", "RRRKKKKFKK..", "RRKBBBBBK...", ".RKbBBBbK...", "..KBBBBK....", "...KTTK.....", "...KKKK....."};
static const char* const QUEST_ATTACK[]={"...KKKK.....", "..KHHHHK.W..", ".KHHHHhhKW..", ".KhFFFEFKW..", ".KRFFFFFKW..", ".RRKKKKKGK..", "RRKBBBBFKK..", "RRKBBBBBK...", ".RKbBBBbK...", "..KBBKBBK...", "..KTK.KTK...", "..KK...KK..."};
static const char* const SLIME_A[]={"........", "..KKKK..", ".KLSSSSK", "KSSKSSKSK", "KsSSSSSsK", ".KKKKKKK."};
static const char* const SLIME_B[]={"..KKKK..", ".KLSSSK.", "KSSKSKSK", "KSSSSSSK", "KsSSSSsK", ".KKKKKK."};
static const char* const ALIEN_A[]={"..PPPP..", ".PCCCCP.", "PPPPPPPP", ".Y.Y.Y.Y", "........"};
static const char* const ALIEN_B[]={".GGGG.", "GgGGGG", "GGGgGG", "GGGGgG", "GgGGGG", ".GGGG."};
static const char* const SHIP[]={"....W....", "...WCW...", "...WCW...", "..WWWWW..", ".RWBWBWR.", "RWWWWWWWR", "R.WW.WW.R", "..O...O.."};
static const uint8_t QUEST_PALETTE[]={75,22,18,34,72,196,206,222,104,120,130,156,70,250,204,164,69,22,18,34,66,64,116,236,98,38,70,165,82,222,52,64,87,238,242,255,71,244,192,64,84,112,72,42};
static const uint8_t SKY_STARS[]={60,60,90,130,130,170,230,230,255};
static const uint8_t ALIEN_COLORS[]={80,200,80,220,67,140,230,255,89,255,220,80};
