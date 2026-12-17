#include <fatfs/ff.h>
#include <vector>
#include <emscripten/emscripten.h>

u64 web_clock=1'000'000;
uint8_t web_pixels[44*3]{};
unsigned web_revision=0;
std::set<std::string> web_saved_paths;
static std::vector<uint8_t> storage;

static void put32(unsigned n){
    for(int i=0;i<4;i++)storage.push_back((n>>(8*i))&255);
}
static unsigned get32(const uint8_t *data){
    return unsigned(data[0]) | unsigned(data[1])<<8 | unsigned(data[2])<<16 | unsigned(data[3])<<24;
}
extern "C" {
EMSCRIPTEN_KEEPALIVE unsigned web_get_revision(){return web_revision;}
EMSCRIPTEN_KEEPALIVE uint8_t *web_leds_raw(){return web_pixels;}
EMSCRIPTEN_KEEPALIVE uint8_t *web_snapshot(){
    storage.clear();
    for(const auto& path:web_saved_paths){
        FILE *file=fopen(path.c_str(),"rb");
        if(!file)continue;
        fseek(file,0,SEEK_END);long size=ftell(file);rewind(file);
        if(size<0||size>65536){fclose(file);continue;}
        put32(path.size());put32(size);
        storage.insert(storage.end(),path.begin(),path.end());
        auto offset=storage.size();storage.resize(offset+size);
        if(size)fread(storage.data()+offset,1,size,file);
        fclose(file);
    }
    return storage.data();
}
EMSCRIPTEN_KEEPALIVE unsigned web_snapshot_size(){return storage.size();}
EMSCRIPTEN_KEEPALIVE uint8_t *web_import_buffer(unsigned size){
    if(size>3'000'000)return nullptr;
    storage.resize(size);
    return storage.data();
}
EMSCRIPTEN_KEEPALIVE void web_restore(){
    mkdir("/sd",0777);mkdir("/sd/presets",0777);mkdir("/sd/uservoice",0777);mkdir("/sd/uservoices",0777);mkdir("/sd/user",0777);
    for(size_t pos=0;pos+8<=storage.size();){
        unsigned path_size=get32(&storage[pos]);pos+=4;
        unsigned size=get32(&storage[pos]);pos+=4;
        if(path_size>255||path_size>storage.size()-pos||size>storage.size()-pos-path_size)break;
        std::string path(reinterpret_cast<char*>(&storage[pos]),path_size);pos+=path_size;
        if(path.starts_with("/sd/")&&path.find("..")==std::string::npos&&path.find('\0')==std::string::npos){
            FILE *file=fopen(path.c_str(),"wb");
            if(file){
                if(size)fwrite(storage.data()+pos,1,size,file);
                fclose(file);web_saved_paths.insert(path);
            }
        }
        pos+=size;
    }
    storage.clear();
}
}
