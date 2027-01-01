// Independent linear-scan arena planner. End is the completion fence (exclusive).
namespace arena {
using U=unsigned long long;
struct Buffer {U start,end,bytes,offset=0;};
static int plan(const wchar_t* file){
 FILE* f=_wfopen(file,L"rb");require(f,"Cannot open tensor intervals");
 S s(1048577,0);size_t count=fread(s.data(),1,s.size(),f);bool bad=ferror(f);fclose(f);
 require(!bad&&count<s.size(),"Interval file exceeds 1 MiB");s.resize(count);
 const char *p=s.data(),*last=p+s.size();
 auto skip=[&](){while(p<last&&isspace((unsigned char)*p))++p;};
 auto number=[&](){
  skip();U v=0;auto r=from_chars(p,last,v);
  require(r.ec==errc()&&(r.ptr==last||isspace((unsigned char)*r.ptr)),"Expected unsigned integer");
  p=r.ptr;return v;
 };
 U budget=number(),alignment=number();
 require(alignment&&alignment<=65536&&!(alignment&(alignment-1)),"Invalid alignment");
 vector<Buffer> buffers;
 for(skip();p<last;skip()){
  Buffer b{number(),number(),number()};
  require(b.start<b.end&&b.bytes&&b.bytes<=(1ULL<<46)&&buffers.size()<8192,"Invalid tensor range or size");
  b.bytes=(b.bytes+alignment-1)&~(alignment-1);
  buffers.push_back(b);
 }
 require(!buffers.empty(),"No intervals");
 vector<size_t> order;
 for(size_t i=0;i<buffers.size();i++)order.push_back(i);
 stable_sort(order.begin(),order.end(),[&](size_t a,size_t b){
  auto& x=buffers[a];auto& y=buffers[b];
  return x.start!=y.start?x.start<y.start:x.bytes>y.bytes;
 });
 multimap<U,size_t> pending;
 map<U,U> gaps;
 U peak=0,minimum=0,live=0,high=0,total=0;
 for(size_t i:order){
  auto& b=buffers[i];
  while(!pending.empty()&&pending.begin()->first<=b.start){
   auto& old=buffers[pending.begin()->second];pending.erase(pending.begin());
   live-=old.bytes;
   U lo=old.offset,hi=lo+old.bytes;
   auto right=gaps.lower_bound(lo);
   if(right!=gaps.end()&&right->first==hi){hi+=right->second;right=gaps.erase(right);}
   if(right!=gaps.begin()){
    auto left=prev(right);
    if(left->first+left->second==lo){lo=left->first;gaps.erase(left);}
   }
   if(hi==high)high=lo;else gaps[lo]=hi-lo;
  }
  auto best=gaps.end();
  for(auto it=gaps.begin();it!=gaps.end();++it)
   if(it->second>=b.bytes&&(best==gaps.end()||it->second<best->second))best=it;
  if(best==gaps.end()){b.offset=high;high+=b.bytes;}
  else{
   b.offset=best->first;U tail=best->second-b.bytes;gaps.erase(best);
   if(tail)gaps[b.offset+b.bytes]=tail;
  }
  pending.emplace(b.end,i);live+=b.bytes;minimum=max(minimum,live);total+=b.bytes;peak=max(peak,high);
 }
 printf("{\"arena\":%llu,\"livePeak\":%llu,\"sum\":%llu,\"fits\":%s,\"offsets\":[",peak,minimum,total,peak<=budget?"true":"false");
 for(size_t i=0;i<buffers.size();i++)printf("%s%llu",i?",":"",buffers[i].offset);
 puts("]}");return 0;
}
}
