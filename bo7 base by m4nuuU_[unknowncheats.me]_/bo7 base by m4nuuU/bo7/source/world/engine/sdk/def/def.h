#pragma once
#include <cstdint>

struct client_bits_t
{
    int array[7];
};

struct name_entry // i took it for this base from a guy on 
    //uc called: "Eternityforks" so, all credits to him for this struct.
{
    char     pad_0000[12];   // 0x0000
    int32_t  index;          // 0x000C (clientNum)
    char     name[36];       // 0x0010
    char     nameWithHash[64];
    int32_t  rank_mp;
    int32_t  prestige_mp;
    int32_t  rank_alien;
    char     clanAbbrev[9];
    uint8_t  clanTagType;
    int32_t  location;
    int32_t  health;
    bool     isMLGSpectator;
    bool     isMLGFollower;
    int32_t  indexMLGFollower;
    char     bountyCount;
    uint32_t perkIconName;
    int32_t  squadIndex;
};