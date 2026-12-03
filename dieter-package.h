/* Stored ZIP64 package: host/ entries become a local runtime cache; assets/
 * stay in Dieter.data and are read directly by the game's AAsset backend. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
static uint16_t pk16(const unsigned char *p) { return p[0] | (uint16_t)p[1]<<8; }
static uint32_t pk32(const unsigned char *p) { return pk16(p) | (uint32_t)pk16(p+2)<<16; }
static uint64_t pk64(const unsigned char *p) { return pk32(p) | (uint64_t)pk32(p+4)<<32; }
static uint32_t pk_crc(uint32_t c, const unsigned char *p, size_t n) {
    static uint32_t table[256]; static int ready;
    if (!ready) { for (unsigned i=0;i<256;i++) { uint32_t v=i; for(int j=0;j<8;j++)v=(v>>1)^((v&1)?0xedb88320u:0);table[i]=v;} ready=1; }
    while(n--) c=table[(c^*p++)&255]^(c>>8); return c;
}
static int pk_dirs(wchar_t *path) {
    for (wchar_t *p=path+3;*p;p++) if (*p==L'\\') {
        *p=0; BOOL ok=CreateDirectoryW(path,NULL); DWORD err=GetLastError(); *p=L'\\';
        if(!ok && err!=ERROR_ALREADY_EXISTS) return 0;
    }
    return 1;
}
/* 0: ordinary development folder; 1: complete data package; -1: failed. */
static int prepare_package(wchar_t *folder, size_t cap) {
    wchar_t archive[4096], cache[4096], marker[4096];
    if(swprintf(archive,4096,L"%ls\\Dieter.data",folder)<0) return -1;
    if(GetFileAttributesW(archive)==INVALID_FILE_ATTRIBUTES) return 0;
    DWORD nc=GetEnvironmentVariableW(L"DIETER_CACHE_DIR",cache,3900);
    if(nc>=3900)return -1;
    if(!nc) {
        nc=GetEnvironmentVariableW(L"LOCALAPPDATA",cache,3900);
        if(!nc || nc>=3900)return -1;
        wcscat(cache,L"\\Dieter\\1.0.0\\");
    } else if(cache[nc-1]!=L'\\')wcscat(cache,L"\\");
    if(!pk_dirs(cache)) return -1;
    FILE *f=_wfopen(archive,L"rb"); if(!f)return -1;
    unsigned char *tail=NULL,*cd=NULL,*buf=NULL; int ok=0, core=0;
    _fseeki64(f,0,SEEK_END); int64_t size=_ftelli64(f);
    size_t tn=size<65557?(size_t)size:65557;
    if(tn<22)goto done;
    tail=malloc(tn); if(!tail)goto done;
    _fseeki64(f,size-(int64_t)tn,SEEK_SET); if(fread(tail,1,tn,f)!=tn)goto done;
    int64_t e=-1; for(int64_t i=(int64_t)tn-22;i>=0;i--) if(pk32(tail+i)==0x06054b50 && i+22+pk16(tail+i+20)==(int64_t)tn){e=i;break;}
    if(e<0)goto done;
    uint64_t count=pk16(tail+e+10), length=pk32(tail+e+12), offset=pk32(tail+e+16);
    if(e>=20 && pk32(tail+e-20)==0x07064b50) {
        unsigned char z[56]; _fseeki64(f,(int64_t)pk64(tail+e-12),SEEK_SET);
        if(fread(z,1,56,f)!=56 || pk32(z)!=0x06064b50)goto done;
        count=pk64(z+32);length=pk64(z+40);offset=pk64(z+48);
    }
    if(length>64*1024*1024 || offset>(uint64_t)size || length>(uint64_t)size-offset)goto done;
    cd=malloc((size_t)length);buf=malloc(1024*1024);if(!cd||!buf)goto done;
    _fseeki64(f,(int64_t)offset,SEEK_SET);if(fread(cd,1,(size_t)length,f)!=length)goto done;
    uint32_t id=~pk_crc(~0u,cd,(size_t)length), prior=0;
    swprintf(marker,4096,L"%lspackage.crc",cache);
    FILE *mf=_wfopen(marker,L"rb");if(mf){if(fread(&prior,1,4,mf)!=4)prior=0;fclose(mf);}
    for(uint64_t p=0,k=0;k<count;k++) {
        if(p+46>length || pk32(cd+p)!=0x02014b50)goto done;
        unsigned char *h=cd+p;unsigned nl=pk16(h+28),xl=pk16(h+30),cl=pk16(h+32);
        if(p+46+nl+xl+cl>length)goto done;
        uint64_t us=pk32(h+24),cs=pk32(h+20),lho=pk32(h+42);
        const unsigned char *x=h+46+nl,*xe=x+xl;
        while(x+4<=xe){unsigned tag=pk16(x),sz=pk16(x+2);const unsigned char*q=x+4;if(q+sz>xe)goto done;
            if(tag==1){if(us==0xffffffffu){if(q+8>x+4+sz)goto done;us=pk64(q);q+=8;}
                if(cs==0xffffffffu){if(q+8>x+4+sz)goto done;cs=pk64(q);q+=8;}
                if(lho==0xffffffffu){if(q+8>x+4+sz)goto done;lho=pk64(q);}}
            x+=4+sz;}
        p+=46+nl+xl+cl;
        if(nl<6 || memcmp(h+46,"host/",5) || h[46+nl-1]=='/')continue;
        if(nl>=1500 || pk16(h+10)!=0 || us!=cs)goto done;
        char rel[1500];memcpy(rel,h+51,nl-5);rel[nl-5]=0;
        if(strstr(rel,"..")||strchr(rel,':')||rel[0]=='/'||rel[0]=='\\')goto done;
        for(char*q=rel;*q;q++)if(*q=='/')*q='\\';
        wchar_t wr[1500],out[4096],temp[4128];
        if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,rel,-1,wr,1500))goto done;
        if(swprintf(out,4096,L"%ls%ls",cache,wr)<0)goto done;
        if(!strcmp(rel,"wzm.exe")||!strcmp(rel,"libgame.so")||!strcmp(rel,"libzgslppm.so")||
           !strcmp(rel,"libvmpc.so")||!strcmp(rel,"baseimage.bin")||!strcmp(rel,"lab_original_split.bin"))core++;
        WIN32_FILE_ATTRIBUTE_DATA attrs;int exists=GetFileAttributesExW(out,GetFileExInfoStandard,&attrs);
        int mutable_file=!strncmp(rel,"fs\\",3)||!strcmp(rel,"wzm_settings.ini")||!strcmp(rel,"wzm_equipment.json");
        if(exists && (mutable_file || (prior==id && (((uint64_t)attrs.nFileSizeHigh<<32)|attrs.nFileSizeLow)==us)))continue;
        unsigned char local[30];if(lho>(uint64_t)size-30)goto done;
        _fseeki64(f,(int64_t)lho,SEEK_SET);if(fread(local,1,30,f)!=30||pk32(local)!=0x04034b50)goto done;
        uint64_t data=lho+30+pk16(local+26)+pk16(local+28);
        if(data>(uint64_t)size || us>(uint64_t)size-data || !pk_dirs(out))goto done;
        swprintf(temp,4128,L"%ls.%lu.part",out,GetCurrentProcessId());FILE *o=_wfopen(temp,L"wb");if(!o)goto done;
        _fseeki64(f,(int64_t)data,SEEK_SET);uint64_t left=us;uint32_t crc=~0u;
        while(left){size_t n=left>1024*1024?1024*1024:(size_t)left;
            if(fread(buf,1,n,f)!=n||fwrite(buf,1,n,o)!=n){fclose(o);DeleteFileW(temp);goto done;}
            crc=pk_crc(crc,buf,n);left-=n;
            Sleep(25); /* at most about 40 MiB/s while preparing the cache */
        }
        if(fclose(o)!=0 || ~crc!=pk32(h+16)){DeleteFileW(temp);goto done;}
        if(!MoveFileExW(temp,out,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){DeleteFileW(temp);goto done;}
    }
    if(core!=6)goto done;
    mf=_wfopen(marker,L"wb");if(!mf)goto done;fwrite(&id,1,4,mf);fclose(mf);
    wchar_t sources[8192];swprintf(sources,8192,L"%lsbaseimage.bin;%ls",cache,archive);
    if(!SetEnvironmentVariableW(L"WZM_APKS",sources)||!SetEnvironmentVariableW(L"WZM_ORIGINAL_SPLIT",L"lab_original_split.bin"))goto done;
    if(wcslen(cache)>=cap)goto done;
    wcscpy(folder,cache);ok=1;
done:
    free(tail);free(cd);free(buf);fclose(f);return ok?1:-1;
}
