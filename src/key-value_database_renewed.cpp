#include<fcntl.h>
#include<sys/stat.h>
#include<unistd.h>
#include<cstring>
#include<utility>
#include<cassert>
#include<algorithm>
#include<vector>
#include<string>
#include<cstdio>
#include<cctype>
namespace readin{
    char buf[1<<18],*p1,*p2;
    #define gc() (p1==p2&&(p2=(p1=buf)+fread(buf,1,1<<18,stdin),p1==p2)?0:*p1++)
    char ch;
    void readstr(char*ptr){
        do ch=gc();
        while(ch==' '||ch=='\n'||ch=='\r'||ch=='\0'||ch==EOF);
        while(ch!=' '&&ch!='\n'&&ch!='\r'&&ch!='\0'&&ch!=EOF){
            *ptr++=ch;
            ch=gc();
        }
        *ptr='\0';
    }
    int readint(){
        int x=0,neg=0;
        while(!isdigit(ch=gc()))
            neg|=(ch=='-');
        do x=x*10+ch-'0';
        while(isdigit(ch=gc()));
        return neg?-x:x;
    }
}
struct File{
    static const off_t aLgn=4096;
    alignas(aLgn) inline static char buf[aLgn];
    int fd;
    off_t sz;
    File(const char* path,off_t init_sz){
        fd=::open(path,O_RDWR);
        if(fd<0){
            fd=::open(path,O_RDWR|O_CREAT,0644);
            sz=init_sz;
            ::ftruncate(fd,sz);
        }else{
            struct stat st{};
            ::fstat(fd,&st);
            sz=st.st_size;
            assert(!(sz%aLgn));
        }
    }
    void read(off_t pos){
        ::pread(fd,buf,aLgn,pos);
    }
    void write(off_t pos){
        ::pwrite(fd,buf,aLgn,pos);
        if(pos==sz)sz+=aLgn;
    }
    void append(off_t add_sz){
        sz+=add_sz;
        ::ftruncate(fd,sz);
    }
    void bt_write(off_t pos,size_t len,const void *dat){
        ::pwrite(fd,dat,len,pos);
    }
    void* bt_read(off_t pos,size_t len){
        void *ptr=new char[len];
        ::pread(fd,ptr,len,pos);
        return ptr;
    }
    void copy(off_t tar,off_t src,size_t len){
        if(!len)return;
        char* temp=new char[len];
        ::pread(fd,temp,len,src);
        ::pwrite(fd,temp,len,tar);
        delete[] temp;
    }
};
template<class val_t>
struct HashTable:File{
    const int buc_sz,key_sz,value_sz=sizeof(val_t);
    HashTable(int cnt,int len):File("./pos.dat",cnt*aLgn)
        ,buc_sz(cnt),key_sz(len){}
    int Hash(const unsigned char *info){
        unsigned long long temp=257;
        while(*info)temp=(temp^(*info++))*1099511628211ull;
        return temp%buc_sz;
    }
    std::pair<val_t,off_t> get(const char *key,bool auto_create=1,val_t df_val={},bool wt=0){
        int pos=Hash((const unsigned char*)key);
        while(true){
            read(pos*aLgn);
            off_t ofst=0;
            val_t temp;
            while(aLgn-ofst>=value_sz+key_sz){
                int idx=std::strlen(buf+ofst)+1;
                if(idx==1){
                    if(!auto_create)return {df_val,-1};
                    int len=std::strlen(key)+1;
                    std::memcpy(buf+ofst,key,len);
                    std::memcpy(buf+ofst+len,&df_val,value_sz);
                    bt_write(pos*aLgn+ofst,len+value_sz,buf+ofst);
                    return {df_val,pos*aLgn+ofst+len};
                }
                if(!std::strcmp(buf+ofst,key)){
                    std::memcpy(&temp,buf+ofst+idx,value_sz);
                    if(wt)bt_write(pos*aLgn+ofst+idx,value_sz,&df_val);
                    return {temp,pos*aLgn+ofst+idx};
                }
                ofst+=idx+value_sz;
            }
            pos++;
            if(pos*aLgn==sz)
                append(aLgn);
        }
    }
};
template<int value_sz>
struct parallelVector:File{
    const int base_cnt;
    const off_t base_sz;
    off_t used_sz;
    struct info{
        off_t st,ed,sz;
        int sorted,tot;
    };
    parallelVector(int cnt,int ori_sz):File("./val.dat",cnt*aLgn),base_cnt(cnt),base_sz(ori_sz){
        off_t* temp=(off_t*)bt_read(0,sizeof(off_t));
        used_sz=std::max(base_sz,*temp);
        delete[] (char*)temp;
    }
    ~parallelVector(){
        bt_write(0,sizeof(off_t),&used_sz);
    }
    info alloc(int len){
        info pos(used_sz,used_sz,len*base_sz,0,0);
        used_sz+=len*base_sz;
        if(used_sz>sz)append(base_cnt*aLgn);
        return pos;
    }
    info push_back(info pos,const void *dat,size_t len){
        if(pos.st+pos.sz-pos.ed<len){
            info nw_pos=alloc(std::max((off_t)1,pos.sz/base_sz*2));
            nw_pos.ed+=pos.ed-pos.st;
            copy(nw_pos.st,pos.st,pos.ed-pos.st);
            std::memcpy(&pos,&nw_pos,sizeof(off_t)*3);
        }
        bt_write(pos.ed,len,dat);
        pos.ed+=len;
        pos.tot++;
        return pos;
    }
    std::pair<void*,off_t> get(info pos){
        return {bt_read(pos.st,pos.ed-pos.st),pos.ed-pos.st};
    }
    info rewrite(info pos,const void *dat,size_t len){
        bt_write(pos.st,len,dat);
        pos.ed=pos.st+len;
        return pos;
    }
};
std::pair<std::vector<int>,bool>arrange(const void* dat,off_t len,int& sorted,int& tot){
    if(!len){
        delete[] (char*)dat;
        return {std::vector<int>(),0};
    }
    std::vector<int>arr,ans;
    int sz=len/sizeof(int);
    arr.resize(sz);
    memcpy(arr.data(),dat,len);
    delete[] (char*)dat;
    if(sorted==tot)return {arr,0};
    std::stable_sort(arr.begin()+sorted,arr.end(),[](int a,int b){
        return (a<0?~a:a)<(b<0?~b:b);
    });
    auto p=std::unique(arr.rbegin(),arr.rend()-sorted,[](int a,int b){
        return a==b||a==~b;
    }).base(),q=arr.begin();
    while(p!=arr.end()){
        int temp=(*p>=0?*p:~*p);
        while(q!=arr.begin()+sorted){
            if(*q<temp)ans.push_back(*q++);
            else{
                if(*q==temp)q++;
                break;
            }
        }
        if(*p>=0)ans.push_back(temp);
        p++;
    }
    while(q!=arr.begin()+sorted)
        ans.push_back(*q++);
    sorted=tot=ans.size();
    return {ans,1};
}
HashTable<parallelVector<sizeof(int)>::info>A(8192,65);
parallelVector<sizeof(int)>B(8192,64);
int main(){
    int n=readin::readint();
    char op[7],id[65];
    while(n--){
        readin::readstr(op);
        readin::readstr(id);
        if(!std::strcmp("find",op)){
            auto [B_pos,A_pos]=A.get(id,0);
            if(A_pos<0){
                printf("null\n");
                continue;
            }
            auto [ptr,len]=B.get(B_pos);
            auto [C,dirty]=arrange(ptr,len,B_pos.sorted,B_pos.tot);
            if(C.empty())printf("null");
            else for(int i=0;i<C.size();i++)
                printf("%d ",C[i]);
            printf("\n");
            if(dirty){
                B_pos=B.rewrite(B_pos,C.data(),sizeof(int)*C.size());
                A.bt_write(A_pos,sizeof(B_pos),&B_pos);
            }
            continue;
        }
        int val=readin::readint(),flg=std::strcmp("delete",op);
        if(!flg)val=~val;
        auto [B_pos,A_pos]=A.get(id,flg);
        if(A_pos<0)continue;
        B_pos=B.push_back(B_pos,&val,sizeof(int));
        A.bt_write(A_pos,sizeof(B_pos),&B_pos);
    }
    return 0;
}
// cd Bookstore-2026
// g++-16 -Wall -Wextra -Wshadow -Wconversion -std=c++23 -fsanitize=address,undefined -o code src/key-value_database_renewed.cpp