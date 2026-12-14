#pragma once
// SHA-1 and SHA-256 (FIPS 180-4), the same digests on every platform. Used to identify ROM files and runs.
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace mk5digest {
inline uint32_t rotl(uint32_t x,int n){return (x<<n)|(x>>(32-n));}
inline uint32_t rotr(uint32_t x,int n){return (x>>n)|(x<<(32-n));}
// The message padded to whole 64-byte blocks with its big-endian bit length.
inline std::vector<uint8_t> padded(const uint8_t* data,size_t size){
    std::vector<uint8_t> m(data,data+size);m.push_back(0x80);
    while(m.size()%64!=56)m.push_back(0);
    const uint64_t bits=uint64_t(size)*8;
    for(int i=7;i>=0;--i)m.push_back(uint8_t(bits>>(i*8)));
    return m;
}
inline uint32_t word(const uint8_t* p){return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];}
template<size_t N> std::string hex(const std::array<uint32_t,N>& h){
    constexpr char digits[]="0123456789abcdef";std::string text;text.reserve(N*8);
    for(uint32_t v:h)for(int s=28;s>=0;s-=4)text.push_back(digits[(v>>s)&15]);
    return text;
}
inline std::string sha1(const uint8_t* data,size_t size){
    std::array<uint32_t,5> h{0x67452301,0xefcdab89,0x98badcfe,0x10325476,0xc3d2e1f0};
    const auto m=padded(data,size);
    for(size_t block=0;block<m.size();block+=64){
        uint32_t w[80];
        for(int t=0;t<16;++t)w[t]=word(&m[block+t*4]);
        for(int t=16;t<80;++t)w[t]=rotl(w[t-3]^w[t-8]^w[t-14]^w[t-16],1);
        uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4];
        for(int t=0;t<80;++t){
            const uint32_t f=t<20?(b&c)|(~b&d):t<40?b^c^d:t<60?(b&c)|(b&d)|(c&d):b^c^d;
            const uint32_t k=t<20?0x5a827999:t<40?0x6ed9eba1:t<60?0x8f1bbcdc:0xca62c1d6;
            const uint32_t next=rotl(a,5)+f+e+k+w[t];e=d;d=c;c=rotl(b,30);b=a;a=next;
        }
        h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;
    }
    return hex(h);
}
inline std::string sha256(const uint8_t* data,size_t size){
    static constexpr uint32_t k[64]={
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,
        0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,
        0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,
        0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    std::array<uint32_t,8> h{0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    const auto m=padded(data,size);
    for(size_t block=0;block<m.size();block+=64){
        uint32_t w[64];
        for(int t=0;t<16;++t)w[t]=word(&m[block+t*4]);
        for(int t=16;t<64;++t){
            const uint32_t s0=rotr(w[t-15],7)^rotr(w[t-15],18)^(w[t-15]>>3),s1=rotr(w[t-2],17)^rotr(w[t-2],19)^(w[t-2]>>10);
            w[t]=w[t-16]+s0+w[t-7]+s1;
        }
        uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],hh=h[7];
        for(int t=0;t<64;++t){
            const uint32_t t1=hh+(rotr(e,6)^rotr(e,11)^rotr(e,25))+((e&f)^(~e&g))+k[t]+w[t];
            const uint32_t t2=(rotr(a,2)^rotr(a,13)^rotr(a,22))+((a&b)^(a&c)^(b&c));
            hh=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2;
        }
        h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=hh;
    }
    return hex(h);
}
}
