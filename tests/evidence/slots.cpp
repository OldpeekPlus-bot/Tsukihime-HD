#include <unistd.h>
#include <stdint.h>
#include <cstdio>
#include <cstring>
#include <cassert>
#include <string>
#include <vector>
#include <sys/stat.h>
using Uint32=uint32_t;
extern "C" uint32_t SDL_crc32(uint32_t,const void*,size_t);
using SlotBytes = std::vector<unsigned char>;
bool validSlot(const std::string &path, SlotBytes &data)
{
    FILE *in = ::fopen(path.c_str(), "rb");
    if (!in) return false;
    long length = fseek(in, 0, SEEK_END) == 0 ? ftell(in) : -1;
    if (length < 32768 || length > 16 * 1024 * 1024) { fclose(in); return false; }
    rewind(in);
    data.resize(length);
    bool ok = fread(data.data(), 1, data.size(), in) == data.size();
    fclose(in);
    if (!ok) return false;
    if (!memcmp(data.data(), "HD08", 4)) {
        Uint32 crc;
        memcpy(&crc, data.data()+4, 4);
        if (crc != SDL_crc32(0, data.data()+8, data.size()-8)) return false;
        data.erase(data.begin(), data.begin()+8);
    } else {
        // Legacy 1.0.10 / HD.6 slots have no checksum. Check the script tail.
        if (data.back() != '*') {
            Uint32 line, colon;
            memcpy(&line, data.data()+data.size()-8, 4);
            memcpy(&colon, data.data()+data.size()-4, 4);
            if (line == 0 || line > 500000 || colon > 4096) return false;
        }
    }
    return !memcmp(data.data(), "ONS\002\010", 5);
}

bool commitSlot(const std::string &target, const unsigned char *src, size_t length)
{
    if (!src || length < 32768 || length > 16*1024*1024-8 || memcmp(src, "ONS\002\010", 5)) return false;
    auto tmp = target+".tmp", backup = target+".bak";
    FILE *out = ::fopen(tmp.c_str(), "wb");
    if (!out) return false;
    Uint32 crc = SDL_crc32(0, src, length);
    bool ok = fwrite("HD08", 1, 4, out)==4 && fwrite(&crc, 1, 4, out)==4 &&
        fwrite(src, 1, length, out)==length && fflush(out)==0 && fsync(fileno(out))==0;
    if (fclose(out)) ok = false;
    SlotBytes bytes;
    ok = ok && validSlot(tmp, bytes);
    if (ok && validSlot(target, bytes)) {
        // Keep the old slot reachable even if power fails between renames.
        auto pending = backup+".tmp";
        ::remove(pending.c_str());
        ok = ::link(target.c_str(), pending.c_str())==0 &&
             ::rename(pending.c_str(), backup.c_str())==0;
        ::remove(pending.c_str());
    }
    if (ok && ::rename(tmp.c_str(), target.c_str())==0) return true;
    ::remove(tmp.c_str());
    return false;
}
int main(){
    SlotBytes orig,next,out;
    assert(validSlot("save3.dat",orig));
    next=orig;
    next[120] ^= 1;
    for(const std::string s: {"save1.dat", "save1000.dat"}){
        assert(commitSlot(s,orig.data(),orig.size()));
        assert(commitSlot(s,next.data(),next.size()));
        assert(validSlot(s,out)&&out==next);
        assert(validSlot(s+".bak",out)&&out==orig);
        assert(!mkdir((s+".tmp").c_str(),0700));
        assert(!commitSlot(s,orig.data(),orig.size()));
        assert(validSlot(s,out)&&out==next);
        assert(!rmdir((s+".tmp").c_str()));
        assert(!truncate(s.c_str(),orig.size()-1));
        assert(!validSlot(s,out));
        assert(validSlot(s+".bak",out)&&out==orig);
        assert(commitSlot(s,out.data(),out.size()));
        assert(validSlot(s,out)&&out==orig);
        FILE *f=fopen(s.c_str(),"r+b"); assert(f);
        fseek(f,80,SEEK_SET); int old=fgetc(f); fseek(f,80,SEEK_SET);fputc(old^1,f);fclose(f);
        assert(!validSlot(s,out));
        assert(validSlot(s+".bak",out)&&out==orig);
        printf("%s OK: legacy, commit, backup, failed-write rollback, truncation, restore, CRC bitflip\n",s.c_str());
    }
}
