#pragma GCC optimize("Ofast")
#include<fcntl.h>
#include<sys/stat.h>
#include<unistd.h>
#include<cstring>
#include<utility>
#include<cassert>
#include<algorithm>
#include<vector>
#include<string>
#include<unordered_map>
#include<cstdio>
#include<cctype>
#define buc_cnt 65536
struct File{
    static const off_t aLgn=2048;
    inline static char buf[aLgn];
    int fd;
    off_t sz;
    File(const char* path,off_t init_sz){
        fd=::open(path,O_RDWR);
        if(fd<0){
            fd=::open(path,O_RDWR|O_CREAT,0644);
            sz=init_sz;
            if(::ftruncate(fd,sz)<0)assert(0);
        }else{
            struct stat st{};
            ::fstat(fd,&st);
            sz=st.st_size;
            if(init_sz)assert(!(sz%aLgn));
        }
    }
    ~File(){
        if(fd>=0)::close(fd);
    }
    void read(off_t pos){
        if(::pread(fd,buf,aLgn,pos)<0)assert(0);
    }
    void write(off_t pos){
        if(::pwrite(fd,buf,aLgn,pos)<0)assert(0);
        if(pos==sz)sz+=aLgn;
    }
    void append(off_t add_sz){
        sz+=add_sz;
        if(::ftruncate(fd,sz)<0)assert(0);
    }
    void bt_write(off_t pos,size_t len,const char *dat){
        if(!len)return;
        if(::pwrite(fd,dat,len,pos)<0)assert(0);
        if(pos+(off_t)len>sz)sz=pos+(off_t)len;
    }
    std::string bt_read(off_t pos,size_t len){
        std::string res(len,'\0');
        if(len&&::pread(fd,res.data(),len,pos)<0)assert(0);
        return res;
    }
    void copy(off_t tar,off_t src,size_t len){
        if(!len)return;
        std::string temp(len,'\0');
        if(::pread(fd,temp.data(),len,src)<0)assert(0);
        if(::pwrite(fd,temp.data(),len,tar)<0)assert(0);
    }
};
template<class val_t>
struct HashTable:File{
    const int buc_sz,key_sz,value_sz=(int)sizeof(val_t);
    HashTable(const char*path,int cnt,int len):File(path,(off_t)cnt*aLgn)
        ,buc_sz(cnt),key_sz(len){}
    int Hash(const std::string& info){
        unsigned long long temp=257;
        for(unsigned char c:info)temp=(temp^c)*1099511628211ull;
        return (int)(temp%(unsigned long long)buc_sz);
    }
    std::pair<val_t,off_t> get(const std::string& key,bool auto_create=1,val_t df_val={},bool wt=0){
        int pos=Hash(key);
        while(true){
            read((off_t)pos*aLgn);
            off_t ofst=0;
            val_t temp{};
            while(aLgn-ofst>=value_sz+key_sz){
                int idx=(int)std::strlen(buf+ofst)+1;
                if(idx==1){
                    if(!auto_create)return {df_val,-1};
                    int len=(int)key.size()+1;
                    std::memcpy(buf+ofst,key.c_str(),(size_t)len);
                    std::memcpy(buf+ofst+len,&df_val,(size_t)value_sz);
                    bt_write((off_t)pos*aLgn+ofst,(size_t)(len+value_sz),buf+ofst);
                    return {df_val,(off_t)pos*aLgn+ofst+len};
                }
                if(!std::strcmp(buf+ofst,key.c_str())){
                    std::memcpy(&temp,buf+ofst+idx,(size_t)value_sz);
                    if(wt)bt_write((off_t)pos*aLgn+ofst+idx,(size_t)value_sz,(const char*)&df_val);
                    return {temp,(off_t)pos*aLgn+ofst+idx};
                }
                ofst+=idx+value_sz;
            }
            pos++;
            if((off_t)pos*aLgn==sz){
                if(!auto_create)return {df_val,-1};
                append(aLgn);
            }
        }
    }
};
template<int value_sz>
struct parallelVector:File{
    const int base_cnt;
    const off_t base_sz;
    off_t used_sz;
    struct info{
        off_t st=0,ed=0,sz=0;
        int sorted=0,tot=0;
    };
    parallelVector(const char*path,int cnt,off_t ori_sz):File(path,(off_t)cnt*aLgn),base_cnt(cnt),base_sz(ori_sz){
        std::string temp=bt_read(0,sizeof(off_t));
        off_t saved=0;
        std::memcpy(&saved,temp.data(),sizeof(off_t));
        used_sz=std::max(base_sz,saved);
    }
    ~parallelVector(){
        bt_write(0,sizeof(off_t),(const char*)&used_sz);
    }
    info alloc(off_t len){
        info pos{used_sz,used_sz,len*base_sz,0,0};
        used_sz+=len*base_sz;
        while(used_sz>sz)append((off_t)base_cnt*aLgn);
        return pos;
    }
    info push_back(info pos,const std::string& dat){
        if(pos.st+pos.sz-pos.ed<(off_t)dat.size()){
            off_t need=pos.ed-pos.st+(off_t)dat.size();
            off_t nw_cnt=std::max((off_t)1,pos.sz/base_sz*2);
            while(nw_cnt*base_sz<need)nw_cnt*=2;
            info nw_pos=alloc(nw_cnt);
            nw_pos.ed+=pos.ed-pos.st;
            copy(nw_pos.st,pos.st,(size_t)(pos.ed-pos.st));
            pos.st=nw_pos.st;pos.ed=nw_pos.ed;pos.sz=nw_pos.sz;
        }
        bt_write(pos.ed,dat.size(),dat.data());
        pos.ed+=(off_t)dat.size();
        pos.tot++;
        return pos;
    }
    std::string get(info pos){
        return bt_read(pos.st,(size_t)(pos.ed-pos.st));
    }
    info rewrite(info pos,const std::string& dat){
        bt_write(pos.st,dat.size(),dat.data());
        pos.ed=pos.st+(off_t)dat.size();
        return pos;
    }
};
std::string fmt_money(long long v){
    std::string s=std::to_string(v/100);
    s.push_back('.');
    s.push_back((char)(v%100/10+'0'));
    s.push_back((char)(v%10+'0'));
    return s;
}
struct book_system{
    struct bookinfo{
        bool exist=0;
        char info[183]{};
        long long count=0;
        long long price=0;
        bookinfo(bool init=0):exist(init){}
        std::string get_name()const{return info;}
        std::string get_autr()const{return info+61;}
        std::string get_kywd()const{return info+122;}
        void set_name(const std::string& s){std::memset(info,0,61);std::memcpy(info,s.data(),s.size());}
        void set_autr(const std::string& s){std::memset(info+61,0,61);std::memcpy(info+61,s.data(),s.size());}
        void set_kywd(const std::string& s){std::memset(info+122,0,61);std::memcpy(info+122,s.data(),s.size());}
    };
    struct bookdata{
        bookinfo info;
        off_t pos=0;
        std::string isbn;
    };
    inline static const bookinfo ept{0},ori{1};
    HashTable<bookinfo>dat{"data/book.dat",buc_cnt,21};
    HashTable<parallelVector<61+sizeof(bookinfo)>::info>posi{"data/index.dat",buc_cnt,62};
    parallelVector<61+sizeof(bookinfo)>grp{"data/group.dat",buc_cnt,256};
    bookinfo get_info(off_t pos){
        bookinfo res{};
        std::string s=dat.bt_read(pos,sizeof(bookinfo));
        std::memcpy(&res,s.data(),sizeof(bookinfo));
        return res;
    }
    std::pair<bookinfo,off_t>select(const std::string& isbn,bool auto_create=1){
        auto [nw_info,pos]=auto_create?dat.get(isbn,1,ept):dat.get(isbn,0);
        if(auto_create&&!nw_info.exist){
            dat.bt_write(pos,sizeof(ori),(const char*)&ori);
            update_idx(isbn,ori);
            nw_info=ori;
        }
        return {nw_info,pos};
    }
    void change(off_t pos,const bookinfo& info){
        dat.bt_write(pos,sizeof(info),(const char*)&info);
    }
    void add(const std::string& key,const std::string& value){
        auto [grp_pos,posi_pos]=posi.get(key);
        grp_pos=grp.push_back(grp_pos,value);
        posi.bt_write(posi_pos,sizeof(grp_pos),(const char*)&grp_pos);
    }
    void update_idx(const std::string& isbn,const bookinfo& info){
        std::string out=output(isbn,info);
        add("0",out);
        if(info.info[0])add("1"+info.get_name(),out);
        if(info.info[61])add("2"+info.get_autr(),out);
        if(info.info[122]){
            std::string kw=info.get_kywd(),cur;
            for(char c:kw){
                if(c=='|'){add("3"+cur,out);cur.clear();}
                else cur.push_back(c);
            }
            if(!cur.empty())add("3"+cur,out);
        }
    }
    std::pair<std::string,bool>arrange(std::string raw,int& sorted,int& tot){
        if(raw.empty())return {std::string(),0};
        if(sorted==tot)return {std::move(raw),0};
        std::vector<std::string>arr;
        char pre='\n';
        for(char c:raw){
            if(pre=='\n')arr.push_back(std::string());
            arr.back().push_back(pre=c);
        }
        std::sort(arr.begin()+sorted,arr.end());
        std::string ans,pending;
        auto mid=arr.begin()+sorted;
        sorted=0;
        for(auto i=arr.begin(),j=mid;i!=mid||j!=arr.end();){
            auto &it=(j==arr.end()||(i!=mid&&*i<*j))?i:j;
            if(pending=="")pending=*it++;
            else if(pending==*it){
                pending="";it++;
            }else{
                sorted++;
                ans+=pending;
                pending=*it++;
            }
        }
        if(pending!="")ans+=pending,sorted++;
        tot=sorted;
        return {ans,1};
    }
    std::string find(const std::string& key){
        auto [grp_pos,posi_pos]=posi.get(key,0);
        if(posi_pos<0)return "\n";
        std::string raw=grp.get(grp_pos);
        auto [ans,dirty]=arrange(std::move(raw),grp_pos.sorted,grp_pos.tot);
        if(dirty){
            grp_pos=grp.rewrite(grp_pos,ans);
            posi.bt_write(posi_pos,sizeof(grp_pos),(const char*)&grp_pos);
        }
        return ans.empty()?"\n":ans;
    }
    std::string output(const std::string& isbn,const bookinfo& info){
        std::string temp=isbn;
        temp.push_back('\t');
        temp+=info.get_name();
        temp.push_back('\t');
        temp+=info.get_autr();
        temp.push_back('\t');
        temp+=info.get_kywd();
        temp.push_back('\t');
        temp+=fmt_money(info.price);
        temp.push_back('\t');
        temp+=std::to_string(info.count);
        temp.push_back('\n');
        return temp;
    }
}book_sys;
struct user_system{
    struct userinfo{
        char info[63]{};
        std::string get_pswd()const{return info;}
        std::string get_name()const{return info+31;}
        int get_priv()const{return info[62]?info[62]-'0':0;}
        void set_pswd(const std::string& s){std::memset(info,0,31);std::memcpy(info,s.data(),s.size());}
        void set_name(const std::string& s){std::memset(info+31,0,31);std::memcpy(info+31,s.data(),s.size());}
        void set_priv(int p){info[62]=(char)(p+'0');}
    };
    std::vector<char>lg_sta;
    std::vector<std::string>user_id;
    std::vector<int>selected;
    std::unordered_map<std::string,int>lg_cnt;
    std::unordered_map<std::string,int>book_pos;
    std::vector<book_system::bookdata>book;
    HashTable<userinfo>dat{"data/user.dat",buc_cnt,31};
    std::pair<userinfo,off_t>query(const std::string& id){
        return dat.get(id,0);
    }
    void login(const std::string& id,int priv){
        lg_sta.push_back((char)(priv+'0'));
        user_id.push_back(id);
        selected.push_back(-1);
        lg_cnt[id]++;
    }
    void logout(){
        lg_sta.pop_back();
        lg_cnt[user_id.back()]--;
        user_id.pop_back();
        selected.pop_back();
    }
    void add(const std::string& id,const userinfo& info){
        dat.get(id,1,info,1);
    }
    void del(const std::string& id){
        dat.get(id,0,{},1);
    }
    int current_priv(){
        return lg_sta.empty()?0:lg_sta.back()-'0';
    }
    std::string current_user(){
        return user_id.empty()?"(guest)":user_id.back();
    }
    bool check_login(const std::string& id){
        auto it=lg_cnt.find(id);
        return it!=lg_cnt.end()&&it->second>0;
    }
    bool check_select(){
        return !selected.empty()&&selected.back()!=-1;
    }
    book_system::bookdata current_book(){
        return book[(size_t)selected.back()];
    }
    void select(const book_system::bookdata& info){
        if(!book_pos.count(info.isbn)){
            book_pos[info.isbn]=(int)book.size();
            selected.back()=(int)book.size();
            book.push_back(info);
        }
        else selected.back()=book_pos[info.isbn];
    }
    void change(const book_system::bookdata& pre,const book_system::bookdata& nw){
        int id=book_pos[pre.isbn];
        book_pos.erase(pre.isbn);
        book_pos[nw.isbn]=id;
        book[(size_t)id]=nw;
    }
}user_sys;
struct finance_system{
    File dat{"data/finance.dat",0};
    std::pair<long long,long long>value{0,0};
    int count=0;
    void init(){
        count=(int)(dat.sz/(off_t)sizeof(value));
        if(count){
            std::string temp=dat.bt_read(dat.sz-(off_t)sizeof(value),sizeof(value));
            std::memcpy(&value,temp.data(),sizeof(value));
        }
    }
    void add(std::pair<long long,long long>nw_value){
        value.first+=nw_value.first;
        value.second+=nw_value.second;
        dat.bt_write(dat.sz,sizeof(value),(const char*)&value);
        count++;
    }
    std::pair<long long,long long>query(int last_count){
        if(last_count==count)return value;
        std::string temp=dat.bt_read(dat.sz-(off_t)sizeof(value)*(last_count+1),sizeof(value));
        std::pair<long long,long long>nw_value{};
        std::memcpy(&nw_value,temp.data(),sizeof(value));
        return {value.first-nw_value.first,value.second-nw_value.second};
    }
}finance_sys;
struct log_system{
    File log{"data/log.txt",0},finance{"data/finance.txt",0},employee{"data/employee.txt",0};
    enum type{Log,Finance,Employee};
    void add(const std::string& info,type tp){
        log.bt_write(log.sz,info.size(),info.data());
        if(tp==Finance)finance.bt_write(finance.sz,info.size(),info.data());
        if(tp==Employee)employee.bt_write(employee.sz,info.size(),info.data());
    }
    void print(type tp){
        std::string s;
        if(tp==Log)s=log.bt_read(0,(size_t)log.sz);
        if(tp==Finance)s=finance.bt_read(0,(size_t)finance.sz);
        if(tp==Employee)s=employee.bt_read(0,(size_t)employee.sz);
        if(!s.empty())fwrite(s.data(),1,s.size(),stdout);
    }
};
// log_system log_sys;
bool chk_id(const std::string& s){
    if(s.empty()||s.size()>30)return 0;
    for(unsigned char c:s)
        if(!std::isalnum(c)&&c!='_')return 0;
    return 1;
}
bool chk_vis(const std::string& s,size_t mx){
    if(s.empty()||s.size()>mx)return 0;
    for(unsigned char c:s)
        if(c<33||c>126)return 0;
    return 1;
}
bool chk_bstr(const std::string& s){
    if(s.empty()||s.size()>60)return 0;
    for(unsigned char c:s)
        if(c<33||c>126||c=='"')return 0;
    return 1;
}
bool parse_uint(const std::string& s,int& out){
    if(s.empty()||s.size()>10)return 0;
    long long v=0;
    for(unsigned char c:s){
        if(!std::isdigit(c))return 0;
        v=v*10+(c-'0');
        if(v>2147483647ll)return 0;
    }
    out=(int)v;
    return 1;
}
bool parse_money(const std::string& s,long long& out){
    if(s.empty()||s.size()>13)return 0;
    size_t dot=s.find('.');
    if(dot==std::string::npos){
        long long v=0;
        for(unsigned char c:s){
            if(!std::isdigit(c))return 0;
            v=v*10+(c-'0');
        }
        out=v*100;
        return 1;
    }
    size_t fl=s.size()-1-dot;
    if(dot==0||(fl!=1&&fl!=2))return 0;
    long long iv=0,fv=0;
    for(size_t i=0;i<dot;i++){
        if(!std::isdigit((unsigned char)s[i]))return 0;
        iv=iv*10+(s[i]-'0');
    }
    for(size_t i=dot+1;i<s.size();i++){
        if(!std::isdigit((unsigned char)s[i]))return 0;
        fv=fv*10+(s[i]-'0');
    }
    out=iv*100+fv*(fl==1?10:1);
    return 1;
}
bool chk_kw(const std::string& s,bool single){
    if(!chk_bstr(s))return 0;
    if(single)return s.find('|')==std::string::npos;
    std::vector<std::string>segs;
    std::string cur;
    for(char c:s){
        if(c=='|'){
            if(cur.empty())return 0;
            segs.push_back(cur);
            cur.clear();
        }else cur.push_back(c);
    }
    if(cur.empty())return 0;
    segs.push_back(cur);
    std::sort(segs.begin(),segs.end());
    return std::unique(segs.begin(),segs.end())==segs.end();
}
bool sys_centre(std::vector<std::string>&tk){
    int priv=user_sys.current_priv();
    if(tk[0]=="su"){
        if(tk.size()<2||tk.size()>3)return 1;
        if(!chk_id(tk[1])||(tk.size()==3&&!chk_id(tk[2])))return 1;
        auto [uinfo,upos]=user_sys.query(tk[1]);
        if(!uinfo.get_priv())return 1;
        if(tk.size()==3){
            if(uinfo.get_pswd()!=tk[2])return 1;
        }else{
            if(priv<=uinfo.get_priv())return 1;
        }
        user_sys.login(tk[1],uinfo.get_priv());
        // log_sys.add("[su] "+tk[1]+"\n",log_system::Log);
        return 0;
    }
    if(tk[0]=="logout"){
        if(tk.size()!=1||priv<1)return 1;
        // std::string u=user_sys.current_user();
        user_sys.logout();
        // log_sys.add("[logout] "+u+"\n",log_system::Log);
        return 0;
    }
    if(tk[0]=="register"){
        if(tk.size()!=4)return 1;
        if(!chk_id(tk[1])||!chk_id(tk[2])||!chk_vis(tk[3],30))return 1;
        if(user_sys.query(tk[1]).first.get_priv())return 1;
        user_system::userinfo nw{};
        nw.set_pswd(tk[2]);nw.set_name(tk[3]);nw.set_priv(1);
        user_sys.add(tk[1],nw);
        // log_sys.add("[register] "+tk[1]+"\n",log_system::Log);
        return 0;
    }
    if(tk[0]=="passwd"){
        if(priv<1||(tk.size()!=3&&tk.size()!=4))return 1;
        if(!chk_id(tk[1]))return 1;
        if(tk.size()==3&&(priv!=7||!chk_id(tk[2])))return 1;
        if(tk.size()==4&&(!chk_id(tk[2])||!chk_id(tk[3])))return 1;
        auto [uinfo,upos]=user_sys.query(tk[1]);
        if(!uinfo.get_priv())return 1;
        if(tk.size()==4&&uinfo.get_pswd()!=tk[2])return 1;
        uinfo.set_pswd(tk.back());
        user_sys.add(tk[1],uinfo);
        // log_sys.add("[passwd] "+user_sys.current_user()+" -> "+tk[1]+"\n",
        //     priv==3?log_system::Employee:log_system::Log);
        return 0;
    }
    if(tk[0]=="useradd"){
        if(priv<3||tk.size()!=5)return 1;
        if(!chk_id(tk[1])||!chk_id(tk[2])||tk[3].size()!=1||!chk_vis(tk[4],30))return 1;
        int np=tk[3][0]-'0';
        if((np!=1&&np!=3&&np!=7)||np>=priv)return 1;
        if(user_sys.query(tk[1]).first.get_priv())return 1;
        user_system::userinfo nw{};
        nw.set_pswd(tk[2]);nw.set_name(tk[4]);nw.set_priv(np);
        user_sys.add(tk[1],nw);
        // log_sys.add("[useradd] "+user_sys.current_user()+" added "+tk[1]+" ("+tk[3]+")\n",
        //     priv==3?log_system::Employee:log_system::Log);
        return 0;
    }
    if(tk[0]=="delete"){
        if(priv<7||tk.size()!=2||!chk_id(tk[1]))return 1;
        if(!user_sys.query(tk[1]).first.get_priv())return 1;
        if(user_sys.check_login(tk[1]))return 1;
        user_sys.del(tk[1]);
        // log_sys.add("[delete] "+user_sys.current_user()+" deleted "+tk[1]+"\n",log_system::Log);
        return 0;
    }
    if(tk[0]=="show"){
        if(tk.size()>=2&&tk[1]=="finance"){
            if(priv<7||tk.size()>3)return 1;
            if(tk.size()==2){
                printf("+ %s - %s\n",fmt_money(finance_sys.value.first).c_str(),fmt_money(finance_sys.value.second).c_str());
                return 0;
            }
            int cnt=0;
            if(!parse_uint(tk[2],cnt)||cnt>finance_sys.count)return 1;
            if(cnt==0){printf("\n");return 0;}
            auto res=finance_sys.query(cnt);
            printf("+ %s - %s\n",fmt_money(res.first).c_str(),fmt_money(res.second).c_str());
            return 0;
        }
        if(priv<1||tk.size()>2)return 1;
        if(tk.size()==1){
            printf("%s",book_sys.find("0").c_str());
            return 0;
        }
        const std::string& arg=tk[1];
        if(arg.starts_with("-ISBN=")){
            std::string v=arg.substr(6);
            if(!chk_vis(v,20))return 1;
            auto [info,pos]=book_sys.select(v,0);
            if(!info.exist)printf("\n");
            else printf("%s",book_sys.output(v,info).c_str());
            return 0;
        }
        if(arg.starts_with("-name=\"")&&arg.size()>8&&arg.back()=='"'){
            std::string v=arg.substr(7,arg.size()-8);
            if(!chk_bstr(v))return 1;
            printf("%s",book_sys.find("1"+v).c_str());
            return 0;
        }
        if(arg.starts_with("-author=\"")&&arg.size()>10&&arg.back()=='"'){
            std::string v=arg.substr(9,arg.size()-10);
            if(!chk_bstr(v))return 1;
            printf("%s",book_sys.find("2"+v).c_str());
            return 0;
        }
        if(arg.starts_with("-keyword=\"")&&arg.size()>11&&arg.back()=='"'){
            std::string v=arg.substr(10,arg.size()-11);
            if(!chk_kw(v,1))return 1;
            printf("%s",book_sys.find("3"+v).c_str());
            return 0;
        }
        return 1;
    }
    if(tk[0]=="buy"){
        if(priv<1||tk.size()!=3)return 1;
        int qty=0;
        if(!chk_vis(tk[1],20)||!parse_uint(tk[2],qty)||qty<=0)return 1;
        auto [info,pos]=book_sys.select(tk[1],0);
        if(!info.exist||info.count<qty)return 1;
        book_sys.update_idx(tk[1],info);
        info.count-=qty;
        book_sys.change(pos,info);
        book_sys.update_idx(tk[1],info);
        if(user_sys.book_pos.count(tk[1]))
            user_sys.book[(size_t)user_sys.book_pos[tk[1]]].info=info;
        long long cost=info.price*qty;
        finance_sys.add({cost,0});
        printf("%s\n",fmt_money(cost).c_str());
        // log_sys.add("[buy] "+user_sys.current_user()+" bought "+tk[1]+" x"+tk[2]+" +"+fmt_money(cost)+"\n",log_system::Finance);
        return 0;
    }
    if(tk[0]=="select"){
        if(priv<3||tk.size()!=2||!chk_vis(tk[1],20))return 1;
        auto [info,pos]=book_sys.select(tk[1]);
        user_sys.select({info,pos,tk[1]});
        // log_sys.add("[select] "+user_sys.current_user()+" selected "+tk[1]+"\n",
        //     priv==3?log_system::Employee:log_system::Log);
        return 0;
    }
    if(tk[0]=="modify"){
        if(priv<3||tk.size()<2||!user_sys.check_select())return 1;
        bool has[5]{};
        std::string v_isbn,v_name,v_autr,v_kywd;
        long long v_price=0;
        for(size_t i=1;i<tk.size();i++){
            const std::string& arg=tk[i];
            if(arg.starts_with("-ISBN=")){
                if(has[0])return 1;
                has[0]=1;v_isbn=arg.substr(6);
                if(!chk_vis(v_isbn,20))return 1;
            }else if(arg.starts_with("-name=\"")&&arg.size()>8&&arg.back()=='"'){
                if(has[1])return 1;
                has[1]=1;v_name=arg.substr(7,arg.size()-8);
                if(!chk_bstr(v_name))return 1;
            }else if(arg.starts_with("-author=\"")&&arg.size()>10&&arg.back()=='"'){
                if(has[2])return 1;
                has[2]=1;v_autr=arg.substr(9,arg.size()-10);
                if(!chk_bstr(v_autr))return 1;
            }else if(arg.starts_with("-keyword=\"")&&arg.size()>11&&arg.back()=='"'){
                if(has[3])return 1;
                has[3]=1;v_kywd=arg.substr(10,arg.size()-11);
                if(!chk_kw(v_kywd,0))return 1;
            }else if(arg.starts_with("-price=")){
                if(has[4])return 1;
                has[4]=1;
                if(!parse_money(arg.substr(7),v_price))return 1;
            }else return 1;
        }
        auto cur=user_sys.current_book();
        off_t nw_pos;
        if(has[0]){
            if(cur.isbn==v_isbn)return 1;
            auto temp=book_sys.dat.get(v_isbn,1);
            if(temp.first.exist)return 1;
            nw_pos=temp.second;
        }
        book_sys.update_idx(cur.isbn,cur.info);
        auto nw=cur;
        if(has[1])nw.info.set_name(v_name);
        if(has[2])nw.info.set_autr(v_autr);
        if(has[3])nw.info.set_kywd(v_kywd);
        if(has[4])nw.info.price=v_price;
        if(has[0]){
            book_sys.change(cur.pos,book_system::ept);
            nw.isbn=v_isbn;
            nw.pos=nw_pos;
            book_sys.change(nw_pos,nw.info);
            user_sys.change(cur,nw);
        }else{
            book_sys.change(cur.pos,nw.info);
            user_sys.book[(size_t)user_sys.selected.back()].info=nw.info;
        }
        book_sys.update_idx(nw.isbn,nw.info);
        // log_sys.add("[modify] "+user_sys.current_user()+" modified "+nw.isbn+"\n",
        //     priv==3?log_system::Employee:log_system::Log);
        return 0;
    }
    if(tk[0]=="import"){
        if(priv<3||tk.size()!=3||!user_sys.check_select())return 1;
        int qty=0;long long cost=0;
        if(!parse_uint(tk[1],qty)||qty<=0||!parse_money(tk[2],cost)||cost<=0)return 1;
        auto cur=user_sys.current_book();
        cur.info=book_sys.get_info(cur.pos);
        book_sys.update_idx(cur.isbn,cur.info);
        cur.info.count+=qty;
        book_sys.change(cur.pos,cur.info);
        user_sys.book[(size_t)user_sys.selected.back()].info=cur.info;
        book_sys.update_idx(cur.isbn,cur.info);
        finance_sys.add({0,cost});
        // std::string rec="[import] "+user_sys.current_user()+" imported "+cur.isbn+" x"+tk[1]+" -"+fmt_money(cost)+"\n";
        // log_sys.add(rec,log_system::Finance);
        // if(priv==3)log_sys.employee.bt_write(log_sys.employee.sz,rec.size(),rec.data());
        return 0;
    }
    // if(tk[0]=="log"){
    //     if(priv<7||tk.size()!=1)return 1;
    //     log_sys.print(log_system::Log);
    //     return 0;
    // }
    // if(tk[0]=="report"){
    //     if(priv<7||tk.size()!=2)return 1;
    //     if(tk[1]=="finance"){log_sys.print(log_system::Finance);return 0;}
    //     if(tk[1]=="employee"){log_sys.print(log_system::Employee);return 0;}
    //     return 1;
    // }
    return 1;
}
int main(){
    finance_sys.init();
    if(!user_sys.query("root").first.get_priv()){
        user_system::userinfo root{};
        root.set_pswd("sjtu");
        root.set_name("root");
        root.set_priv(7);
        user_sys.add("root",root);
    }
    while(true){
        int ch=getchar(),pre=' ';
        std::vector<std::string>S;
        while(ch!=EOF&&ch!='\n'&&ch!='\r'){
            if(ch!=' '){
                if(pre==' ')
                    S.push_back(std::string());
                S.back().push_back((char)ch);
            }
            pre=ch;ch=getchar();
        }
        if((S.size()==0&&ch==EOF)||(S.size()==1&&(S[0]=="quit"||S[0]=="exit")))
            return 0;
        if(S.size()==0)continue;
        if(sys_centre(S))printf("Invalid\n");
    }
}
/*
posible optimize:

string malloc and free

*/