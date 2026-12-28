#include<fcntl.h>
#include<sys/stat.h>
#include<unistd.h>
#include<cstring>
#include<utility>
#include<cassert>
#include<algorithm>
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
            assert(sz%aLgn==0);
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
        while(len){
            read(src);
            write(tar);
            src+=aLgn;
            tar+=aLgn;
            len-=aLgn;
        }
    }
};
template<class val_t>
struct HashTable:File{
    const int buc_sz,key_sz,value_sz=sizeof(val_t);
    HashTable(int cnt,int len):File("./data/pos.dat",cnt*aLgn)
        ,buc_sz(cnt),key_sz(len){}
    int Hash(const unsigned char *info){
        unsigned long long temp=257;
        while(*info)temp=(temp^(*info++))*1099511628211ull;
        return temp%buc_sz;
    }
    std::pair<val_t,off_t> get(const char *key,bool auto_create=1,val_t df_val={0,0,0},bool wt=0){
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
                if(std::strcmp(buf+ofst,key)==0){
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
struct parallelVector:File{
    const int value_sz;
    struct info{
        off_t st,ed,sz;
    };
    info alloc(int len){
        info pos(sz,sz,len*aLgn);
        append(len*aLgn);
        return pos;
    }
    parallelVector(int len):File("./data/val.dat",0),value_sz(len){}
    info push_back(info pos,const void *dat,size_t len){
        if(pos.st+pos.sz-pos.ed<len){
            info nw_pos=alloc(std::max(1ll,pos.sz/aLgn*2));
            nw_pos.ed+=pos.ed-pos.st;
            copy(nw_pos.st,pos.st,pos.ed-pos.st);
            pos=nw_pos;
        }
        bt_write(pos.ed,len,dat);
        pos.ed+=len;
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
std::vector<int>arrange(const void* dat,off_t len){
    std::vector<int>arr,ans;
    int sz=len/sizeof(int);
    arr.resize(sz);
    memcpy(arr.begin(),dat,len);
    std::stable_sort(arr.begin(),arr.end(),[](int a,int b){
        return (a<0?~a:a)<(b<0?~b:b);
    });
    for(auto p=std::unique(arr.rbegin(),arr.rend(),[](int a,int b){
        return a==b||a==~b;
    }).base();p!=arr.end();p++)
        if(*p>=0)ans.push_back(*p);
    return ans;
}
HashTable<parallelVector::info>A(200000,65);
parallelVector B(sizeof(int));
std::vector<int>C;
int main(){
    int n;std::cin>>n;
    while(n--){
        std::string op,id;
        std::cin>>op>>id;
        if(op=="find"){
            auto [B_pos,A_pos]=A.get(id.c_str(),0);
            if(A_pos<0){
                cout<<"null"<<endl;
                continue;
            }
            auto [ptr,len]=B.get(B_pos);
            C=arrange(ptr,len);
            if(C.empty())cout<<"null";
            else for(auto p:C)cout<<p<<' ';
            cout<<endl;
            B_pos=B.rewrite(B_Pos,C.begin(),sizeof(int)*C.size());
            A.bt_write(A_pos,sizeof(B_pos),&B_pos);
            continue;
        }
        int val,flg=(op=="insert");std::cin>>val;
        if(!flg)val=~val;
        auto [B_pos,A_pos]=A.get(id.c_str(),flg);
        if(A_pos<0)continue;
        B_pos=B.push_back(B_pos,&val,sizeof(int));
        A.bt_write(A_pos,sizeof(B_pos),&B_pos);
    }
    return 0;
}
// g++-16 -Wall -Wextra -Wshadow -Wconversion -std=c++23 -fsanitize=address,undefined -o Bookstore-2026/code Bookstore-2026/src/key-value_database_renewed.cpp