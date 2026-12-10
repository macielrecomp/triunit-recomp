#pragma once
#include "mk5_program.hpp"
#include <array>
#include <stdexcept>

namespace mkoperator {
enum class Game { Mk1, Mk2, Mk3 };
// The adjustment bank at CMOS word 800h, one byte per word: T-Unit (MK1, MK2) 16384-byte image, 42 adjustments, checksum
// at word 8A8h; Wolf Unit (MK3, MAME LE-word image) 49152 bytes, 44 adjustments, checksum at word 8B0h (FFADB2A0 writes
// it to 1408B00h). The two image sizes differ, so the image names its board.
struct Bank {unsigned count;size_t checksum;};
inline Bank RequireImage(const std::vector<uint8_t>& image){
    if(image.size()==16384)return {42,0x1150};
    if(image.size()==49152)return {44,0x1160};
    throw std::runtime_error("Operator CMOS must contain exactly 16384 or 49152 bytes");
}
inline size_t ParameterOffset(const std::vector<uint8_t>& image,unsigned index,size_t base){
    const auto bank=RequireImage(image);
    if(index>=bank.count || (base&1) || base>image.size()-bank.count*8)throw std::runtime_error("Operator CMOS parameter outside adjustment bank");
    return base+size_t(index)*8;
}
// The arcade stores a big-endian dword in the low bytes of four 16-bit CMOS words.
inline uint32_t ReadParameter(const std::vector<uint8_t>& image,unsigned index,size_t base=0x1000){
    const auto at=ParameterOffset(image,index,base);
    uint32_t result=0;for(unsigned i=0;i<4;++i)result=(result<<8)|image[at+i*2];return result;
}
inline void WriteParameter(std::vector<uint8_t>& image,unsigned index,uint32_t value,size_t base=0x1000){
    const auto at=ParameterOffset(image,index,base);
    for(unsigned i=0;i<4;++i)image[at+i*2]=uint8_t(value>>(24-i*8));
}
inline uint16_t SettingsChecksum(const std::vector<uint8_t>& image){
    const auto bank=RequireImage(image);uint32_t sum=0;for(size_t i=0;i<bank.count*4;++i)sum+=image[0x1000+i*2];
    return uint16_t(~sum);
}
inline void UpdateSettingsChecksum(std::vector<uint8_t>& image){
    const auto at=RequireImage(image).checksum;const auto checksum=SettingsChecksum(image);
    image[at]=uint8_t(checksum>>8);image[at+2]=uint8_t(checksum);
}
inline bool SettingsChecksumValid(const std::vector<uint8_t>& image){
    const auto at=RequireImage(image).checksum;
    return SettingsChecksum(image)==uint16_t((unsigned(image[at])<<8)|image[at+2]);
}
inline void RequireProgram(const std::vector<uint8_t>& program,Game game){
    const auto* expected=game==Game::Mk1?kMk5ProgramSha256:
        game==Game::Mk2?"45b3285496db555efaf4a3608a4f59845dd47a82e4a0593607e0592f47b36f23":
        "1bc7a53a023f15b20f01398f87e38478a27c670df27ea320e36125d0957ee651";   // mk3::kProgramSha256
    if(!expected || program.size()!=1048576 || Sha256(program)!=expected)
        throw std::runtime_error("Operator adjustment ROM identity differs");
}
inline uint32_t ProgramField(const std::vector<uint8_t>& program,size_t at,unsigned count){
    if(!count || count>4 || at>program.size() || count>program.size()-at)throw std::runtime_error("Operator ROM field outside program");
    uint32_t value=0;for(unsigned i=0;i<count;++i)value|=uint32_t(program[at+i])<<(i*8);return value;
}
// Standard pricing presets: MK1/MK2 58 entries of 56 bytes; MK3 61 entries of 60 bytes at FFCEEC40h (FFB02A10 indexes
// it, presets above 3Dh fall back to 1), its name pointer at word 23.
inline unsigned CoinagePresets(Game game){return game==Game::Mk3?61:58;}
inline size_t CoinageOffset(Game game,unsigned preset){
    if(preset<1 || preset>CoinagePresets(game))throw std::runtime_error("Operator coinage preset outside the ROM table");
    if(game==Game::Mk3)return (0xffceec40u-0xff800000u)/8+size_t(preset-1)*60;
    return ((game==Game::Mk1?0xfffaeed0u:0xffc14c50u)-0xff800000u)/8+size_t(preset-1)*56;
}
inline std::string CoinageLabel(Game game,const std::vector<uint8_t>& program,unsigned preset){
    RequireProgram(program,game);const auto pointer=ProgramField(program,CoinageOffset(game,preset)+(game==Game::Mk3?46:42),4);
    if(pointer<0xff800000u || (pointer&7))throw std::runtime_error("Operator coinage label pointer invalid");
    size_t at=(pointer-0xff800000u)/8;std::string label;
    for(unsigned i=0;i<64;++i){
        if(at>=program.size())throw std::runtime_error("Operator coinage label outside ROM");
        const auto c=program[at++];if(!c)return label;
        // The authenticated pricing labels abbreviate FRANCE with dictionary token 80h.
        if(c==0x80){label+="FRANCE";continue;}
        if(c<32 || c>126)throw std::runtime_error("Operator coinage label is not plain text");
        label+=char(c);
    }
    throw std::runtime_error("Operator coinage label exceeds limit");
}
inline void ApplyCoinage(std::vector<uint8_t>& image,const std::vector<uint8_t>& program,Game game,unsigned preset,bool freeplay){
    RequireImage(image);RequireProgram(program,game);const auto at=CoinageOffset(game,preset);
    // The adjustments each word of the entry goes to, in table order (MK3: FFB06DD0's 17 PUT_ADJ calls).
    static constexpr std::array<unsigned,11> tunit{2,3,4,5,6,7,8,11,12,9,10};
    static constexpr std::array<unsigned,17> wolf{2,3,4,5,24,6,7,8,11,12,9,10,26,27,28,29,30};
    const auto* parameters=game==Game::Mk3?wolf.data():tunit.data();const size_t count=game==Game::Mk3?wolf.size():tunit.size();
    WriteParameter(image,1,preset);
    for(unsigned i=0;i<count;++i){
        const auto word=uint16_t(ProgramField(program,at+i*2,2));
        const auto signedValue=(word&0x8000)?uint32_t(word)|0xffff0000u:uint32_t(word);
        WriteParameter(image,parameters[i],signedValue);
    }
    WriteParameter(image,18,freeplay?1:0);WriteParameter(image,21,1);UpdateSettingsChecksum(image);
}
inline void ResetHighScores(std::vector<uint8_t>& image,const std::vector<uint8_t>& program,Game game){
    RequireImage(image);RequireProgram(program,game);
    // MK3 (FFAB6D70; it does nothing while IN0 bits 1 and 9 at 187FF80h, both sticks down, are held): clear the 135 record words, insert each FFAB6FE0 entry
    // {3 initials, score word} with A4=0 (FFAB63B0, 9 bytes: initials, score low/high, four zero bytes), checksum FFAB73A0.
    const bool mk3=game==Game::Mk3;
    const size_t table=((game==Game::Mk1?0xffdf14c0u:game==Game::Mk2?0xffa28730u:0xffab6fe0u)-0xff800000u)/8;
    // The authenticated factory tables are already ordered by descending streak/score; the original insertion
    // routines shift only below a strictly lower score, so each record lands in its own slot.
    uint32_t sum=0;
    for(unsigned record=0;record<15;++record){
        const size_t src=table+record*(mk3?8:12),dst=0x1800+record*18;
        if(mk3&&record&&ProgramField(program,src+6,2)>ProgramField(program,src-2,2))throw std::runtime_error("MK3 factory ranking not ordered");
        for(unsigned letter=0;letter<3;++letter){
            const auto value=uint8_t(ProgramField(program,src+letter*2,2)-0x41u);
            image[dst+letter*2]=value;sum+=value;
        }
        for(unsigned i=0;i<6;++i){const auto value=mk3&&i>=2?uint8_t(0):program[src+6+i];image[dst+6+i*2]=value;sum+=value;}
    }
    image[0x190e]=uint8_t(sum);image[0x1910]=uint8_t(sum>>8);
}
inline void ApplyMk1Coinage(std::vector<uint8_t>& image,const std::vector<uint8_t>& program,unsigned preset,bool freeplay){ApplyCoinage(image,program,Game::Mk1,preset,freeplay);}
inline void ResetMk1HighScores(std::vector<uint8_t>& image,const std::vector<uint8_t>& program){ResetHighScores(image,program,Game::Mk1);}
inline void ApplyMk2Coinage(std::vector<uint8_t>& image,const std::vector<uint8_t>& program,unsigned preset,bool freeplay){ApplyCoinage(image,program,Game::Mk2,preset,freeplay);}
inline void ResetMk2HighScores(std::vector<uint8_t>& image,const std::vector<uint8_t>& program){ResetHighScores(image,program,Game::Mk2);}
}
