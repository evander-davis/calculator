#include "calc/calculator.hpp"
#include "calc/number_format.hpp"
#include "calc/statistics.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <limits>

// Independent public-key Catalog workflows. The session callback observes
// answers and non-Home editors without exposing implementation state.
namespace {
using namespace calc;
int checks = 0, failures = 0;
const char* section = "setup";
const char* current = "";
const char* output_directory = nullptr;
struct GuardedDisplay { Color before[16], pixels[kLcdWidth*kLcdHeight], after[16]; } display;
Color reference[kLcdWidth*kLcdHeight];
unsigned char record[kSessionSnapshotSize], saved[kSessionSnapshotSize];
bool record_present = false;
std::uint32_t now = 0;

void check(bool value, const char* text) {
    ++checks;if (!value && ++failures <= 60) std::printf("FAIL [%s] %s: %s\n",section,current,text);
}
bool read_record(void*, const char* key, void* output, std::size_t size) {
    if (!record_present || std::strcmp(key,"session-v1") || size != sizeof(record)) return false;
    std::memcpy(output,record,size);return true;
}
bool write_record(void*, const char* key, const void* input, std::size_t size) {
    if (std::strcmp(key,"session-v1") || size != sizeof(record)) return false;
    std::memcpy(record,input,size);record_present=true;return true;
}
std::uint32_t clock_millis(void*) { return now; }
Platform platform{{display.pixels,kLcdWidth,kLcdHeight},{nullptr,read_record,write_record},{nullptr,clock_millis},{}};
void press(Key key) { calc_key_down(key);calc_key_up(key); }
void repeat(Key key,int count) { for(int i=0;i<count;++i)press(key); }
void fresh() {
    record_present=false;now=0;
    std::fill(std::begin(display.before),std::end(display.before),Color(0x5aa5));
    std::fill(std::begin(display.after),std::end(display.after),Color(0x5aa5));
    calc_init(platform);
}
void render() {
    calc_render();
    const auto good=[](Color c){return c==Color(0x5aa5);};
    check(std::all_of(std::begin(display.before),std::end(display.before),good) &&
          std::all_of(std::begin(display.after),std::end(display.after),good),"framebuffer guards remain intact");
    check(!calc_needs_render(),"render consumes dirty state");
}
void save() {
    const auto status=calc_save_state();
    check(status==PersistenceStatus::Saved || status==PersistenceStatus::Unchanged,"session remains valid");
}
void restore() { calc_init(platform);check(calc_persistence_status()==PersistenceStatus::Restored,"session restores"); }
void frame(const char* name) {
    if (!output_directory)return;
    char path[512]{};std::snprintf(path,sizeof(path),"%s/%s.ppm",output_directory,name);
    std::FILE* f=std::fopen(path,"wb");check(f!=nullptr,"screenshot opens");if(!f)return;
    std::fprintf(f,"P6\n320 240\n255\n");
    for(Color c:display.pixels){const unsigned char rgb[]={static_cast<unsigned char>((c>>11)*255/31),
        static_cast<unsigned char>(((c>>5)&63)*255/63),static_cast<unsigned char>((c&31)*255/31)};std::fwrite(rgb,1,3,f);}
    check(std::fclose(f)==0,"screenshot completes");
}
constexpr std::size_t kAns=24+26*(1+2*sizeof(CalcReal));
constexpr std::size_t kHome=kAns+2*sizeof(CalcReal)+4+3;
constexpr std::size_t kHistory=kHome+97+1;
constexpr std::size_t kY=kHistory+8*161+2;
std::size_t end_payload() {
    std::uint32_t size=0;for(int i=0;i<4;++i)size|=std::uint32_t(record[16+i])<<(8*i);return 24+size;
}
struct Draft { char text[kExpressionCapacity]{};int cursor=0; };
void normalize(char* text) { for(char* p=text;*p;++p){if(*p=='\x1c')*p='(';if(*p=='\x1d')*p=')';} }
Draft draft(Screen editor) {
    save();Draft value;
    const std::size_t solver=end_payload()-(97+1+3*(kNumberBufferCapacity+1)+1);
    const std::size_t offset=editor==Screen::Home?kHome:editor==Screen::YEquals?kY:editor==Screen::Solver?solver:solver-97;
    check(offset+kExpressionCapacity<sizeof(record),"editor slot is bounded");
    const unsigned length=record[offset];check(length<kExpressionCapacity,"editor length is bounded");
    std::memcpy(value.text,record+offset+1,std::min<unsigned>(length,kExpressionCapacity-1));normalize(value.text);
    value.cursor=record[offset+kExpressionCapacity];return value;
}
bool same(const Draft& a,const Draft& b){return a.cursor==b.cursor && std::strcmp(a.text,b.text)==0;}
CalcReal saved_number(std::size_t offset) {
    std::uint64_t bits=0;for(std::size_t i=0;i<sizeof(CalcReal);++i)bits|=std::uint64_t(record[offset+i])<<(8*i);
    CalcReal value{};
    if constexpr(sizeof(CalcReal)==sizeof(float)){std::uint32_t b=std::uint32_t(bits);std::memcpy(&value,&b,sizeof(value));}
    else std::memcpy(&value,&bits,sizeof(value));return value;
}
void type(const char* text) {
    for(const char* p=text;*p;++p){
        if(*p>='0'&&*p<='9')press(static_cast<Key>(int(Key::Digit0)+*p-'0'));
        else if(*p>='A'&&*p<='Z')press(static_cast<Key>(int(Key::LetterA)+*p-'A'));
        else switch(*p){case '.':press(Key::Dot);break;case '-':press(Key::Subtract);break;
            case '+':press(Key::Add);break;case '*':press(Key::Multiply);break;case '/':press(Key::Divide);break;
            case '(':press(Key::LParen);break;case ')':press(Key::RParen);break;case ',':press(Key::Comma);break;
            case 'i':press(Key::Imaginary);break;default:check(false,"fixture has a supported semantic key");}
    }
}
void open_catalog(){press(Key::Second);press(Key::Digit0);check(calc_screen()==Screen::MathMenu,"physical Second+0 opens Catalog");}
void query(const char* text){for(const char* p=text;*p;++p){
    if(std::isalpha(static_cast<unsigned char>(*p)))press(static_cast<Key>(int(Key::LetterA)+std::toupper(static_cast<unsigned char>(*p))-'A'));
    else if(*p>='0'&&*p<='9'){press(Key::Second);press(static_cast<Key>(int(Key::Digit0)+*p-'0'));}
    else check(false,"search fixture uses letters or digits");}}
void choose(int index){open_catalog();repeat(Key::Down,index);press(Key::Enter);}

struct Fixture {
    const char* name;const char* inserted;const char* args[4];double real;double imag=0;
    const char* prefix="";const char* suffix="";
};
const Fixture fixtures[]={
    {"abs","abs()",{"-3"},3},{"acos","acos()",{"1"},0},{"acosh","acosh()",{"1"},0},
    {"and"," and ",{},0,0,"1","0"},{"angle","angle()",{"1"},0},{"Ans","Ans",{},7},
    {"asin","asin()",{"0"},0},{"asinh","asinh()",{"0"},0},
    {"atan","atan()",{"0"},0},{"atanh","atanh()",{"0"},0},
    {"binomcdf","binomcdf(,,)",{"4",".5","2"},.6875},{"binompdf","binompdf(,,)",{"4",".5","2"},.375},
    {"chi2cdf","chi2cdf(,,)",{"0","2","2"},.6321205588285576784},
    {"chi2pdf","chi2pdf(,)",{"2","2"},.1839397205857211608},
    {"conj","conj()",{"3+4i"},3,-4},{"cos","cos()",{"0"},1},
    {"cosh","cosh()",{"0"},1},{"e","e",{},2.7182818284590452354},
    {"Fcdf","Fcdf(,,,)",{"0","1","2","2"},.5},
    {"fMax","fMax(,,,)",{"0-(X-1)*(X-1)","X","-5","5"},1},
    {"fMin","fMin(,,,)",{"(X-2)*(X-2)","X","-5","5"},2},
    {"fnInt","fnInt(,,,)",{"X","X","0","1"},.5},{"fPart","fPart()",{"-2.75"},-.75},
    {"Fpdf","Fpdf(,,)",{"1","2","2"},.25},{"gcd","gcd(,)",{"18","24"},6},
    {"geometcdf","geometcdf(,)",{".5","3"},.875},{"geometpdf","geometpdf(,)",{".5","3"},.125},
    {"i","i",{},0,1},{"imag","imag()",{"3+4i"},4},{"int","int()",{"-2.75"},-3},
    {"invBinom","invBinom(,,)",{".95","10",".5"},8},{"invNorm","invNorm(,0,1)",{".5"},0},
    {"invT","invT(,)",{".75","1"},1},{"iPart","iPart()",{"-2.75"},-2},
    {"lcm","lcm(,)",{"6","8"},24},{"ln","ln()",{"1"},0},{"log","log()",{"100"},2},
    {"logBASE","logBASE(,)",{"8","2"},3},{"max","max(,)",{"1","3"},3},{"min","min(,)",{"1","3"},1},
    {"nCr","nCr(,)",{"5","2"},10},{"nDeriv","nDeriv(,,)",{"X*X","X","3"},6},
    {"normalcdf","normalcdf(,,0,1)",{"-1","1"},.6826894921370858972},
    {"normalpdf","normalpdf(,0,1)",{"0"},.3989422804014326779},{"not","not()",{"0"},1},
    {"nPr","nPr(,)",{"5","2"},20},{"or"," or ",{},1,0,"0","1"},{"pi","pi",{},3.1415926535897932385},
    {"piecewise","piecewise(,,,)",{"7","0","8","1"},8},
    {"poissoncdf","poissoncdf(,)",{"2","0"},.1353352832366126919},
    {"poissonpdf","poissonpdf(,)",{"2","0"},.1353352832366126919},{"rand","rand",{},0},
    {"randBin","randBin(,)",{"0",".5"},0},{"randInt","randInt(,)",{"2","2"},2},
    {"randNorm","randNorm(,)",{"7","0"},7},{"real","real()",{"3+4i"},3},
    {"remainder","remainder(,)",{"-5","3"},-2},{"root","root()()",{"3","8"},2},
    {"round","round(,)",{"2.75","1"},2.8},{"sin","sin()",{"0"},0},
    {"sinh","sinh()",{"0"},0},{"sqrt","sqrt()",{"9"},3},
    {"sum","sum(,,,)",{"X","X","1","4"},10},{"tan","tan()",{"0"},0},{"tanh","tanh()",{"0"},0},
    {"tcdf","tcdf(,,)",{"-1","1","1"},.5},{"tpdf","tpdf(,)",{"0","1"},.3183098861837906715},
    {"xor"," xor ",{},1,0,"1","0"},{"! factorial","!",{},120,0,"5",""},
    {"== equal","==",{},1,0,"2","2"},{"!= not equal","!=",{},1,0,"2","3"},
    {"> greater than",">",{},1,0,"3","2"},{">= greater or equal",">=",{},1,0,"2","2"},
    {"< less than","<",{},1,0,"2","3"},{"<= less or equal","<=",{},1,0,"2","2"},
};
static_assert(std::size(fixtures)==75,"independent agreed inventory");
int fixture_index(const char* name) {
    for(int i=0;i<int(std::size(fixtures));++i)if(std::strcmp(fixtures[i].name,name)==0)return i;
    check(false,"named fixture is present");return 0;
}
const Fixture& fixture(const char* name) { return fixtures[fixture_index(name)]; }
bool contains(const char* text,const char* needle){
    for(;*text;++text){std::size_t i=0;while(text[i]&&needle[i]&&std::toupper(static_cast<unsigned char>(text[i]))==std::toupper(static_cast<unsigned char>(needle[i])))++i;
        if(!needle[i])return true;}return !*needle;
}
void expected_insert(const Fixture& f,const char* prefix=""){
    const Draft d=draft(Screen::Home);char expected[kExpressionCapacity]{};std::snprintf(expected,sizeof(expected),"%s%s",prefix,f.inserted);
    check(std::strcmp(d.text,expected)==0,"selection inserts the independent expected template");
    const char* first=std::strchr(f.inserted,'(');
    const int offset=first?int(first-f.inserted+1):int(std::strlen(f.inserted));
    check(d.cursor==int(std::strlen(prefix))+offset,"cursor starts in the first argument or after the scalar/operator");
    if(std::strcmp(d.text,expected)&&failures<=60)std::printf("  got '%s', expected '%s'\n",d.text,expected);
}

void inventory_and_evaluation(){
    section="75 entries and physical template filling";
    for(int i=0;i<int(std::size(fixtures));++i){const Fixture& f=fixtures[i];current=f.name;fresh();type("7");press(Key::Enter);type(f.prefix);
        choose(i);check(calc_screen()==Screen::Home,"successful insertion returns to the editor");expected_insert(f,f.prefix);
        for(int a=0;a<4&&f.args[a];++a){if(a)press(std::strcmp(f.name,"root")==0?Key::Down:Key::Right);type(f.args[a]);}
        type(f.suffix);render();press(Key::Enter);check(calc_debug_home_expression()[0]=='\0',"filled command evaluates through ordinary Enter");save();
        const double re=saved_number(kAns),im=saved_number(kAns+sizeof(CalcReal));
        double tolerance=sizeof(CalcReal)==sizeof(float)?3e-6:3e-10;
        if(std::strcmp(f.name,"nDeriv")==0)tolerance=sizeof(CalcReal)==sizeof(float)?.006:1e-7;
        if(std::strcmp(f.name,"fMin")==0||std::strcmp(f.name,"fMax")==0)tolerance=1e-5;
        const bool random=std::strcmp(f.name,"rand")==0;
        check(std::isfinite(re)&&std::isfinite(im)&&(random?(re>=0&&re<1&&im==0):
              (std::fabs(re-f.real)<=tolerance*std::max(1.,std::fabs(f.real))&&std::fabs(im-f.imag)<=tolerance)),
              "result matches an analytic value or the stated random range");
        if(failures<=60&&(!std::isfinite(re)||(!random&&std::fabs(re-f.real)>tolerance*std::max(1.,std::fabs(f.real)))))
            std::printf("  answer %.17g%+.17gi, expected %.17g%+.17gi\n",re,im,f.real,f.imag);
    }
}

void search_navigation_and_exclusions(){
    section="search, wrap, page, reset and exclusions";
    for(const char* q:{"SIN","InV","CDF","chi2","part","rand","equal","greater","factorial"}){
        for(int index=0;index<int(std::size(fixtures));++index)if(contains(fixtures[index].name,q)){
            current=fixtures[index].name;fresh();open_catalog();query(q);int at=0;
            for(int earlier=0;earlier<index;++earlier)at+=contains(fixtures[earlier].name,q);
            repeat(Key::Down,at);press(Key::Enter);expected_insert(fixtures[index]);
        }
    }
    current="full-list navigation";fresh();open_catalog();press(Key::Up);press(Key::Enter);expected_insert(fixtures[std::size(fixtures)-1]);
    fresh();open_catalog();repeat(Key::Down,int(std::size(fixtures)));press(Key::Enter);expected_insert(fixtures[0]);
    fresh();open_catalog();press(Key::Right);press(Key::Enter);expected_insert(fixtures[9]);
    fresh();open_catalog();repeat(Key::Right,20);press(Key::Enter);expected_insert(fixtures[std::size(fixtures)-1]);
    fresh();open_catalog();press(Key::Right);repeat(Key::Left,20);press(Key::Enter);expected_insert(fixtures[0]);
    fresh();open_catalog();query("sin");press(Key::Down);press(Key::Delete);press(Key::Enter);expected_insert(fixture("asin"));
    fresh();open_catalog();query("sin");press(Key::Back);press(Key::Enter);expected_insert(fixture("asin"));
    fresh();open_catalog();query("sin");open_catalog();press(Key::Enter);expected_insert(fixtures[0]);
    // Automatic alpha legends: S=LN, I=SQUARE, N=LOG; no Alpha presses.
    fresh();open_catalog();press(Key::Ln);press(Key::Square);press(Key::Log);repeat(Key::Down,2);press(Key::Enter);expected_insert(fixture("sin"));
    // C=PRGM H=FRAC<>DEC I=SQUARE, then one-shot Second+2 for chi2.
    fresh();open_catalog();press(Key::Program);press(Key::FracDecimal);press(Key::Square);press(Key::Second);press(Key::Digit2);press(Key::Enter);expected_insert(fixture("chi2cdf"));
    for(const char* q:{"randIntNoRep","Rect","Polar","solver","mean","median","exp","zzzzzzzzzzzzzzzzzzzz"}){
        current=q;fresh();type("42");press(Key::Left);const Draft before=draft(Screen::Home);
        open_catalog();query(q);render();press(Key::Enter);
        check(calc_screen()==Screen::MathMenu,"an absent command cannot dismiss or insert from an empty result set");
        check(same(before,draft(Screen::Home)),"empty search and Enter preserve the underlying draft");
        press(Key::Clear);check(calc_screen()==Screen::Home&&same(before,draft(Screen::Home)),"Clear always returns unchanged");
    }
    current="query capacity";fresh();open_catalog();query("zzzzzzzzzzzzzzzzzzzz");repeat(Key::Delete,16);press(Key::Enter);expected_insert(fixtures[0]);
}

void open_editor(Screen screen){
    if(screen==Screen::YEquals)press(Key::YEquals);
    else if(screen==Screen::Statistics)press(Key::Stat);
    else if(screen==Screen::Solver){press(Key::Math);press(Key::Alpha);press(Key::Program);}
    check(calc_screen()==screen,"physical keys reach the target editor");
}
void editor_preservation_and_capacity(){
    section="editor ownership, browsing state and transactional capacity";
    for(Screen editor:{Screen::Home,Screen::YEquals,Screen::Statistics,Screen::Solver}){
        current="editor round trip";fresh();type("17");press(Key::Enter);open_editor(editor);type("42");press(Key::Left);
        const Draft before=draft(editor);std::memcpy(saved,record,sizeof(saved));
        open_catalog();query("cdf");repeat(Key::Down,17);repeat(Key::Right,3);render();press(Key::Clear);
        check(calc_screen()==editor&&same(before,draft(editor)),"browsing and Clear preserve draft and cursor");
        check(std::memcmp(saved,record,sizeof(saved))==0,"browsing does not alter serialized calculator state");
        open_catalog();query("rand");save();restore();
        check(calc_screen()==editor&&same(before,draft(editor)),"restart while Catalog is open restores the original editor");
        check(saved_number(kAns)==17,"browsing/restart does not evaluate or consume Ans");
        open_catalog();press(Key::Second);press(Key::Vars);press(Key::Clear);
        check(calc_screen()==editor&&same(before,draft(editor)),"DISTR switch preserves the original editor target");
        open_catalog();press(Key::Second);press(Key::Math);press(Key::Clear);
        check(calc_screen()==editor&&same(before,draft(editor)),"TEST switch preserves the original editor target");
    }
    for(int index=0;index<int(std::size(fixtures));++index){const auto& f=fixtures[index];current=f.name;
        for(int over=0;over<2;++over){fresh();char text[kExpressionCapacity]{};
            const int length=kExpressionCapacity-1-int(std::strlen(f.inserted))+over;
            std::memset(text,'1',length);const int cursor=length/2;calc_debug_set_home_expression(text,cursor);
            const Draft before=draft(Screen::Home);choose(index);
            if(over){check(calc_screen()==Screen::MathMenu,"capacity failure retains Catalog for recovery");
                check(same(before,draft(Screen::Home)),"capacity failure preserves draft and cursor atomically");
                render();if(std::strcmp(f.name,"nDeriv")==0)frame("catalog-full-expression");press(Key::Clear);
                check(calc_screen()==Screen::Home&&same(before,draft(Screen::Home)),"Clear after capacity failure returns to the original draft");
            }else{const Draft after=draft(Screen::Home);check(calc_screen()==Screen::Home&&std::strlen(after.text)==kExpressionCapacity-1,"exactly fitting template succeeds");
                save();restore();check(same(after,draft(Screen::Home)),"full-capacity template survives restart without evaluation");}
        }
    }
    current="untouched statistics cell";fresh();press(Key::Stat);save();std::memcpy(saved,record,sizeof(saved));open_catalog();query("sin");press(Key::Clear);save();
    check(std::memcmp(saved,record,sizeof(saved))==0,"opening/canceling does not begin editing an untouched list cell");
    const NumericList* list=calc_debug_list(0);check(list&&list->count==0,"browsing does not append a list element");
}

void nonhome_insertion_and_recovery(){
    section="non-Home insertion, incomplete persistence and recovery";
    for(Screen editor:{Screen::YEquals,Screen::Statistics,Screen::Solver}){
        current=editor==Screen::YEquals?"Y=":editor==Screen::Statistics?"Statistics":"Solver";
        fresh();type("17");press(Key::Enter);open_editor(editor);type("2+");save();
        unsigned char context[kHome-24]{};std::memcpy(context,record+24,sizeof(context));
        choose(fixture_index("sqrt"));const Draft incomplete=draft(editor);
        check(calc_screen()==editor&&std::strcmp(incomplete.text,"2+sqrt()")==0&&incomplete.cursor==7,
              "Catalog inserts at the active non-Home cursor");
        check(std::memcmp(context,record+24,sizeof(context))==0,"pasting preserves variables, Ans and RNG state");
        restore();check(calc_screen()==editor&&same(incomplete,draft(editor)),"incomplete non-Home template survives restart");
        type("9");const Draft complete=draft(editor);render();
        check(std::strcmp(complete.text,"2+sqrt(9)")==0&&complete.cursor==8,"restored insertion cursor accepts the intended argument");
        if(editor==Screen::Statistics){press(Key::Enter);const NumericList* list=calc_debug_list(0);
            check(list&&list->count==1&&list->values[0]==5,"Catalog expression commits a real list value");
        }else if(editor==Screen::YEquals){press(Key::Graph);render();
            check(calc_debug_last_graph_evaluations()>0,"Catalog-created Y= expression is sampled by Graph");
        }
        save();check(saved_number(kAns)==17,"non-Home insertion does not change Home Ans");
    }
    current="Statistics capacity recovery";fresh();press(Key::Stat);repeat(Key::Digit1,90);
    const Draft before=draft(Screen::Statistics);std::memcpy(saved,record,sizeof(saved));choose(fixture_index("sqrt"));
    check(calc_screen()==Screen::MathMenu&&same(before,draft(Screen::Statistics)),"full list-cell draft rejects the whole template");
    press(Key::Clear);save();check(std::memcmp(saved,record,sizeof(saved))==0,"failed insertion preserves Statistics editing state and cell contents");
    press(Key::Clear);type("3");press(Key::Enter);const NumericList* list=calc_debug_list(0);
    check(list&&list->count==1&&list->values[0]==3,"list editor recovers after dismissing the full draft");

    for(Key screen_key:{Key::Window,Key::Graph,Key::Table}){
        current="Home fallback from another screen";fresh();type("2+");press(screen_key);choose(fixture_index("sqrt"));
        check(calc_screen()==Screen::Home,"a screen without an expression editor returns insertion to Home");
        type("9");press(Key::Enter);save();check(saved_number(kAns)==5,"fallback completes the preserved Home draft");
    }
}

void rendering_and_help(){
    section="Catalog rendering and selected help";current="screenshots";
    fresh();open_catalog();render();frame("catalog-browse");
    check(calc_millis_until_tick()==std::numeric_limits<std::uint32_t>::max(),"static Catalog does not request cursor blink wakeups");
    std::memcpy(reference,display.pixels,sizeof(reference));now+=1000;calc_tick();
    check(!calc_needs_render(),"idle Catalog remains clean after time advances");
    press(Key::Down);render();int changed=0;
    for(int y=194;y<218;++y)for(int x=0;x<kLcdWidth;++x)changed+=reference[y*kLcdWidth+x]!=display.pixels[y*kLcdWidth+x];
    check(changed>20,"selection changes its signature and descriptive help");
    query("chi2");render();frame("catalog-search-chi2");
    open_catalog();query("fmin");render();frame("catalog-extrema-help");
    open_catalog();query("missing");render();frame("catalog-no-results");
    open_catalog();query("zzzzzzzzzzzzzzzz");render();frame("catalog-search-capacity");
    bool caret_visible=true;for(int y=22;y<=36;++y)caret_visible&=display.pixels[y*kLcdWidth+240]==Color(0x001f);
    check(caret_visible,"the full 16-character search retains a visible insertion mark");
    for(int i=0;i<100;++i){press(i%2?Key::Right:Key::Left);render();}
    press(Key::Clear);type("2+3");press(Key::Enter);save();check(saved_number(kAns)==5,"menu stress recovers to ordinary calculator input");
}
} // namespace

int main(int argc,char** argv){
    if(argc>1)output_directory=argv[1];
    inventory_and_evaluation();search_navigation_and_exclusions();editor_preservation_and_capacity();nonhome_insertion_and_recovery();rendering_and_help();
    std::printf("%d independent Catalog checks, %d failures (%s)\n",checks,failures,sizeof(CalcReal)==sizeof(float)?"float":"double");
    return failures?1:0;
}
