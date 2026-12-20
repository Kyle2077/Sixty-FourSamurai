#pragma once
#include "hd3d.h"

namespace rooms {
// A stage may have several distinct floors under a single sound/lighting ID.
// The source charts are validated separately for both geometry banks.
inline uint8_t extra(unsigned stage,unsigned rom,unsigned page,unsigned pal,bool four,
                     bool level,bool deckHeight){
    const auto bank=[rom](unsigned anchor,unsigned before,unsigned last){
        return rom>=anchor-7*before && rom<=last && (rom+7*before-anchor)%7==0;
    };
    if(stage==1){
        if(four && pal==0x4d0 && (page==12 || page==0) &&
           ((deckHeight && bank(0xbd960,48,0xbda38)) ||
            (level && bank(0xd44f3,32,0xd460b))))return Ship;
        if(!four && level && pal==0x700 && page==8 && bank(0xbd9f3,48,0xbda31))return Rug;
        if(four && level && pal==0x4f0 && page==2 && bank(0xc83c0,32,0xc8605))return Harbour;
    }
    if(!level)return 2;
    if(stage==8 && four && page==15 && bank(0x270676,32,0x27120e) &&
       (pal==0x4c0 || pal==0x460))return Gallery;
    if(stage==9 && four && page==1 && pal==0x400 && bank(0x10a71e,32,0x10a866))return Grotto;
    if(stage==13 && four && page==13 && pal==0x550 && bank(0x29c739,32,0x29c946))return Vault;
    // Exclude the hanging trim and pillars that use the same texture pages.
    if(stage==33 && !four && page==10 && pal==0x500 && bank(0x11a91d,120,0x11aa74))return Gold;
    if(stage==26 && !four && page==9 && pal==0x400 && bank(0x10e961,120,0x10eab8))return Seal;
    if(stage==27 && four && page==15 && pal==0x400 && bank(0x11330e,120,0x113465))return Ivory;
    return 2;
}

// Adjacent near/far models have identical atlas coordinates. Do not tag
// by palette alone: 8:470 is straw at the inn and timber at the house.
inline uint8_t identify(unsigned stage,unsigned rom,unsigned page,unsigned pal,bool level){
    const auto bank=[rom](unsigned first,unsigned last){
        return rom>=first && rom<=last && (rom-first)%7==0;
    };
    if(stage==11 && page==8 && bank(0x2a35b0,0x2a37cb)){
        if(level && (pal==0x470 || pal==0x4b0 || pal==0x460))return Inn;
        if(!level && (pal==0x450 || pal==0x4a0 || pal==0x430 || pal==0x4c0 ||
                      pal==0x4f0 || pal==0x400 || pal==0x410))return InnWall;
    }
    if(stage==28 && bank(0x2ae6a0,0x2aec81)){
        if(level && (page==8 || page==13) && pal==0x470)return House;
        if(rom==0x2aeb4d && page==13 && pal==0x460)return House; // moving hatch, including bevel
        if(!level && ((page==13 && (pal==0x4c0 || pal==0x4d0 || pal==0x4f0 || pal==0x440)) ||
                      (page==8 && pal==0x4a0)))return HouseWall;
    }
    if(stage==13 && level && page==13 && pal==0x510 && bank(0x2676c2,0x267907))return Cellar;
    if(stage==16 && level && bank(0x2a6b79,0x2a6fa1) &&
       ((page==14 && (pal==0x450 || pal==0x400)) || (page==13 && pal==0x550)))return Clock;
    if(stage==6 && level && page==14 && pal==0x560 && bank(0x28d938,0x28dbc3))return Chimes;
    return 2;
}
}
