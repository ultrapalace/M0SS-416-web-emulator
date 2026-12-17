#pragma once
#include <platform.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <set>

using UINT=unsigned;
using BYTE=uint8_t;
using FSIZE_t=size_t;
using FRESULT=int;
struct FATFS {};
struct FIL { FILE *file=nullptr; };
struct FILINFO { char fname[256]; unsigned fattrib; FSIZE_t fsize; };
extern unsigned web_revision;
extern std::set<std::string> web_saved_paths;
constexpr int FR_OK=0,FR_NO_FILE=1,FR_NO_PATH=2,FR_EXIST=3,FR_DISK_ERR=4;
constexpr int FA_READ=1,FA_WRITE=2,FA_CREATE_ALWAYS=8,AM_DIR=16;
inline std::string web_path(const char *p){
    return !strncmp(p,"SD:",3)?"/sd"+std::string(p+3):std::string(p);
}
inline FRESULT f_open(FIL *f,const char *p,unsigned flags){
    auto path=web_path(p);
    f->file=fopen(path.c_str(),flags&FA_WRITE?"wb+":"rb");
    if(f->file&&(flags&FA_WRITE)){web_saved_paths.insert(path);++web_revision;}
    return f->file?FR_OK:FR_NO_FILE;
}
inline FRESULT f_close(FIL *f){return fclose(f->file)?FR_DISK_ERR:FR_OK;}
inline FRESULT f_sync(FIL *f){return fflush(f->file)?FR_DISK_ERR:FR_OK;}
inline FSIZE_t f_size(FIL *f){
    long pos=ftell(f->file);fseek(f->file,0,SEEK_END);
    long size=ftell(f->file);fseek(f->file,pos,SEEK_SET);return size;
}
inline FRESULT f_read(FIL *f,void *buf,UINT count,UINT *done){
    *done=fread(buf,1,count,f->file);return ferror(f->file)?FR_DISK_ERR:FR_OK;
}
inline FRESULT f_write(FIL *f,const void *buf,UINT count,UINT *done){
    *done=fwrite(buf,1,count,f->file);return ferror(f->file)?FR_DISK_ERR:FR_OK;
}
inline FRESULT f_mkdir(const char *p){
    auto path=web_path(p);if(!mkdir(path.c_str(),0777))return FR_OK;
    struct stat info{};return !stat(path.c_str(),&info)&&S_ISDIR(info.st_mode)?FR_EXIST:FR_DISK_ERR;
}
inline FRESULT f_unlink(const char *p){
    auto path=web_path(p);if(unlink(path.c_str()))return FR_NO_FILE;
    web_saved_paths.erase(path);++web_revision;return FR_OK;
}
struct FFDirectory { ::DIR *dir=nullptr;std::string path; };
inline FRESULT f_opendir(FFDirectory *d,const char *p){
    d->path=web_path(p);d->dir=opendir(d->path.c_str());return d->dir?FR_OK:FR_NO_PATH;
}
inline FRESULT f_readdir(FFDirectory *d,FILINFO *info){
    info->fname[0]=0;
    while(auto *entry=readdir(d->dir)){
        if(!strcmp(entry->d_name,".")||!strcmp(entry->d_name,".."))continue;
        snprintf(info->fname,sizeof info->fname,"%s",entry->d_name);
        struct stat st{};stat((d->path+"/"+entry->d_name).c_str(),&st);
        info->fattrib=S_ISDIR(st.st_mode)?AM_DIR:0;info->fsize=st.st_size;break;
    }
    return FR_OK;
}
inline FRESULT f_findnext(FFDirectory *d,FILINFO *info){return f_readdir(d,info);}
inline FRESULT f_findfirst(FFDirectory *d,FILINFO *info,const char *p,const char *){
    FRESULT result=f_opendir(d,p);return result==FR_OK?f_readdir(d,info):result;
}
inline FRESULT f_closedir(FFDirectory *d){return closedir(d->dir)?FR_DISK_ERR:FR_OK;}
#define DIR FFDirectory
inline FRESULT f_rename(const char *from,const char *to){
    auto source=web_path(from),target=web_path(to);
    if(rename(source.c_str(),target.c_str()))return FR_DISK_ERR;
    web_saved_paths.erase(source);web_saved_paths.insert(target);++web_revision;return FR_OK;
}
