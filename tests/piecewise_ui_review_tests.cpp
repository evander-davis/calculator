#include "calc/calculator.hpp"
#include "calc/number_format.hpp"
#include "calc/statistics.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>

// Independent actual-key UI review. Non-Home drafts and Ans are observed via
// the public session storage callback, without calculator implementation state.
namespace {
using namespace calc;
int checks = 0;
int failures = 0;
const char* section = "setup";
const char* output_directory = nullptr;
struct GuardedDisplay {
    Color before[16];
    Color pixels[kLcdWidth*kLcdHeight];
    Color after[16];
} display;
Color reference[kLcdWidth*kLcdHeight];
unsigned char record[kSessionSnapshotSize];
bool record_present = false;
std::uint32_t now = 0;

void check(bool condition, const char* message) {
    ++checks;
    if (!condition && ++failures <= 60) std::printf("FAIL [%s]: %s\n", section, message);
}
bool read_record(void*, const char* key, void* output, std::size_t size) {
    if (!record_present || std::strcmp(key,"session-v1") != 0 || size != sizeof(record)) return false;
    std::memcpy(output,record,size);return true;
}
bool write_record(void*, const char* key, const void* input, std::size_t size) {
    if (std::strcmp(key,"session-v1") != 0 || size != sizeof(record)) return false;
    std::memcpy(record,input,size);record_present = true;return true;
}
std::uint32_t clock_millis(void*) { return now; }
Platform platform{{display.pixels,kLcdWidth,kLcdHeight},{nullptr,read_record,write_record},
                  {nullptr,clock_millis},{}};
void press(Key key) { calc_key_down(key);calc_key_up(key); }
void repeat(Key key, int count) { for (int i = 0; i < count; ++i) press(key); }
void fresh() {
    record_present = false;
    std::fill(std::begin(display.before),std::end(display.before),Color(0x5aa5));
    std::fill(std::begin(display.after),std::end(display.after),Color(0x5aa5));
    calc_init(platform);
}
void render() {
    calc_render();
    const auto intact = [](Color value) { return value == Color(0x5aa5); };
    check(std::all_of(std::begin(display.before),std::end(display.before),intact) &&
          std::all_of(std::begin(display.after),std::end(display.after),intact),
          "rendering preserves both framebuffer guards");
    check(!calc_needs_render(),"rendering consumes the dirty state");
}
void save() {
    const PersistenceStatus status = calc_save_state();
    check(status == PersistenceStatus::Saved || status == PersistenceStatus::Unchanged,
          "current editor state remains serializable");
}
void restore() {
    calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::Restored,"draft restores successfully");
}
void save_frame(const char* name) {
    if (output_directory == nullptr) return;
    char path[512]{};std::snprintf(path,sizeof(path),"%s/%s.ppm",output_directory,name);
    std::FILE* file = std::fopen(path,"wb");
    check(file != nullptr,"review screenshot opens");
    if (!file) return;
    std::fprintf(file,"P6\n320 240\n255\n");
    for (Color pixel : display.pixels) {
        const unsigned char rgb[] = {static_cast<unsigned char>(((pixel>>11)&31)*255/31),
                                    static_cast<unsigned char>(((pixel>>5)&63)*255/63),
                                    static_cast<unsigned char>((pixel&31)*255/31)};
        std::fwrite(rgb,1,sizeof(rgb),file);
    }
    check(std::fclose(file) == 0,"review screenshot completes");
}

constexpr std::size_t kAnsOffset = 24+26*(1+2*sizeof(CalcReal));
constexpr std::size_t kHomeOffset = kAnsOffset+2*sizeof(CalcReal)+4+3;
constexpr std::size_t kYOffset = kHomeOffset+97+1+8*161+2;
std::size_t payload_end() {
    std::uint32_t size = 0;
    for (int i = 0; i < 4; ++i) size |= std::uint32_t(record[16+i])<<(8*i);
    return 24+size;
}
std::size_t editor_offset(Screen editor) {
    if (editor == Screen::Home) return kHomeOffset;
    if (editor == Screen::YEquals) return kYOffset;
    const std::size_t solver = payload_end()-(97+1+3*(kNumberBufferCapacity+1)+1);
    return editor == Screen::Solver ? solver : solver-97;
}
struct Draft { char text[kExpressionCapacity];int cursor; };
Draft draft(Screen editor) {
    save();
    Draft result{};
    const std::size_t offset = editor_offset(editor);
    check(offset+kExpressionCapacity < sizeof(record),"public session editor stays in record bounds");
    const unsigned length = record[offset];
    check(length < kExpressionCapacity,"serialized draft length is bounded");
    for (unsigned i = 0; i < length && i < sizeof(result.text)-1; ++i) {
        const char c = char(record[offset+1+i]);
        result.text[i] = c == '\x1c' ? '(' : c == '\x1d' ? ')' : c;
    }
    result.cursor = record[offset+kExpressionCapacity];
    return result;
}
bool same_draft(const Draft& a, const Draft& b) {
    return a.cursor == b.cursor && std::strcmp(a.text,b.text) == 0;
}
CalcReal saved_answer() {
    save();
    std::uint64_t bits = 0;
    for (std::size_t i = 0; i < sizeof(CalcReal); ++i) bits |= std::uint64_t(record[kAnsOffset+i])<<(8*i);
    CalcReal value{};
    if constexpr (sizeof(CalcReal) == sizeof(float)) {
        const std::uint32_t narrow = std::uint32_t(bits);std::memcpy(&value,&narrow,sizeof(value));
    } else std::memcpy(&value,&bits,sizeof(value));
    return value;
}

void open_test(int tab = 0) {
    press(Key::Second);press(Key::Math);
    check(calc_screen() == Screen::MathMenu,"physical Second + Math opens TEST");
    if (tab != 0) press(Key::Right);
}
void choose(int tab, int row) {
    open_test(tab);
    press(static_cast<Key>(static_cast<int>(Key::Digit1)+row));
}
void piecewise() { press(Key::Math);press(Key::Alpha);press(Key::Apps); }
void open_editor(Screen screen) {
    if (screen == Screen::YEquals) press(Key::YEquals);
    else if (screen == Screen::Statistics) press(Key::Stat);
    else if (screen == Screen::Solver) { press(Key::Math);press(Key::Alpha);press(Key::Program); }
    check(calc_screen() == screen,"requested editor is reachable through existing physical keys");
}

// Only menu commands and semantic calculator keys insert text. This exercises
// both one-shot layers and comparisons while filling a real template.
void type(const char* text) {
    for (const char* p = text; *p != '\0'; ++p) {
        if (std::strncmp(p," and ",5) == 0) { choose(1,0);p += 4; }
        else if (std::strncmp(p," or ",4) == 0) { choose(1,1);p += 3; }
        else if (std::strncmp(p," xor ",5) == 0) { choose(1,2);p += 4; }
        else if (std::strncmp(p,"not(",4) == 0) { choose(1,3);p += 3; }
        else if (std::strncmp(p,"sqrt(",5) == 0) { press(Key::Second);press(Key::Square);p += 4; }
        else if (std::strncmp(p,"==",2) == 0) { choose(0,0);++p; }
        else if (std::strncmp(p,"!=",2) == 0) { choose(0,1);++p; }
        else if (std::strncmp(p,">=",2) == 0) { choose(0,3);++p; }
        else if (std::strncmp(p,"<=",2) == 0) { choose(0,5);++p; }
        else if (*p == '>') choose(0,2);
        else if (*p == '<') choose(0,4);
        else if (*p >= '0' && *p <= '9') press(static_cast<Key>(static_cast<int>(Key::Digit0)+*p-'0'));
        else if (*p == 'X') press(Key::X);
        else if (*p >= 'A' && *p <= 'Z') press(static_cast<Key>(static_cast<int>(Key::LetterA)+*p-'A'));
        else if (*p == '.') press(Key::Dot);
        else if (*p == '+') press(Key::Add);
        else if (*p == '-') press(Key::Subtract);
        else if (*p == '*') press(Key::Multiply);
        else if (*p == '/') press(Key::Divide);
        else if (*p == '(') press(Key::LParen);
        else if (*p == ')') press(Key::RParen);
        else if (*p == '=') press(Key::Equal);
        else check(false,"review fixture uses only implemented physical input");
    }
}
void fill_piecewise(const char* first, const char* first_test, const char* second, const char* second_test) {
    piecewise();
    type(first);press(Key::Right);type(first_test);press(Key::Right);
    type(second);press(Key::Right);type(second_test);
}

struct Insertion { int tab;int row;const char* text;int inner; };
const Insertion insertions[] = {
    {0,0,"==",2},{0,1,"!=",2},{0,2,">",1},{0,3,">=",2},{0,4,"<",1},{0,5,"<=",2},
    {1,0," and ",5},{1,1," or ",4},{1,2," xor ",5},{1,3,"not()",4},
    {2,0,"piecewise(,,,)",10},
};
void insert(const Insertion& item) { if (item.tab == 2) piecewise();else choose(item.tab,item.row); }

void insertion_and_capacity() {
    section = "insertion and capacity";
    for (Screen editor : {Screen::Home,Screen::YEquals,Screen::Statistics,Screen::Solver}) {
        for (const Insertion& item : insertions) {
            for (int over = -1; over <= 1; ++over) {
                fresh();open_editor(editor);
                const int length = over < 0 ? 2 : kExpressionCapacity-1-int(std::strlen(item.text))+over;
                repeat(Key::Digit1,length);repeat(Key::Left,length-length/2);
                const Draft before = draft(editor);
                insert(item);
                check(calc_screen() == editor,"menu insertion returns to its original editor");
                const Draft after = draft(editor);
                if (over == 1) {
                    check(same_draft(before,after),"a rejected whole operator/template leaves bytes and cursor unchanged");
                } else {
                    char expected[kExpressionCapacity]{};
                    std::memcpy(expected,before.text,std::size_t(before.cursor));
                    std::strcat(expected,item.text);std::strcat(expected,before.text+before.cursor);
                    check(std::strcmp(after.text,expected) == 0,"complete operator/template is inserted at the cursor");
                    check(after.cursor == before.cursor+item.inner,"cursor lands after an operator or inside the first argument");
                    open_test(1);save();restore();
                    check(calc_screen() == editor && same_draft(after,draft(editor)),
                          "a menu restart retains the underlying editor, bytes and cursor");
                }
                render();
            }
        }
    }
    // Control for the existing scientific-function key that uses the same
    // automatic closing-parenthesis insertion path as the new not( item.
    for (Screen editor : {Screen::Home,Screen::YEquals,Screen::Statistics,Screen::Solver}) {
        fresh();open_editor(editor);
        repeat(Key::Digit1,kExpressionCapacity-5);repeat(Key::Left,45);
        const Draft before = draft(editor);
        press(Key::Sin);
        check(same_draft(before,draft(editor)),"physical Sin rejects a partial prefix at the same full-draft boundary");
        render();
    }
}

void menu_navigation_and_screens() {
    section = "menu navigation";
    fresh();type("42");press(Key::Left);const Draft before = draft(Screen::Home);
    open_test();render();save_frame("test-comparison-menu");
    std::memcpy(reference,display.pixels,sizeof(reference));
    press(Key::Down);render();save_frame("test-not-equal-help");
    int changed = 0;
    for (int y = 202; y < 230; ++y) for (int x = 0; x < kLcdWidth; ++x)
        changed += display.pixels[y*kLcdWidth+x] != reference[y*kLcdWidth+x];
    check(changed > 20,"selection changes the operator help region");
    press(Key::Right);render();save_frame("logic-menu");
    repeat(Key::Down,3);render();save_frame("logic-not-help");
    press(Key::Clear);
    check(calc_screen() == Screen::Home && same_draft(before,draft(Screen::Home)),
          "Clear exits TEST/LOGIC without editing the original draft");
    open_test();press(Key::Second);press(Key::Vars);press(Key::Digit1);
    check(std::strcmp(calc_debug_home_expression(),"4normalpdf(,0,1)2") == 0,
          "switching TEST to DISTR preserves the insertion destination");
    fresh();open_test(1);press(Key::Math);repeat(Key::Right,4);press(Key::Digit1);
    check(std::strcmp(calc_debug_home_expression(),"()/()") == 0,
          "switching LOGIC to MATH retains all five ordinary Math tabs");
    fresh();press(Key::Math);repeat(Key::Down,11);render();save_frame("piecewise-menu-help");
    press(Key::Enter);
    check(std::strcmp(calc_debug_home_expression(),"piecewise(,,,)") == 0 && calc_debug_home_cursor() == 10,
          "scrolling to MATH B inserts two value/test pairs at the first value");
    fresh();fill_piecewise("sqrt(X)","X>=0 and X<=10","sqrt(-X)","X<0");
    render();save_frame("piecewise-long-editor-right");
    check(calc_debug_home_scroll_x() > 0,"long comparison conditions scroll with the live cursor");
    std::memcpy(reference,display.pixels,sizeof(reference));now += 500;calc_tick();render();
    check(std::memcmp(reference,display.pixels,sizeof(reference)) != 0,"long conditional editor retains a visible blinking cursor");
    repeat(Key::Left,kExpressionCapacity);render();save_frame("piecewise-long-editor-left");
    check(calc_debug_home_cursor() == 0 && calc_debug_home_scroll_x() == 0,
          "Left returns across every comparison to the visible expression start");
}

void physical_evaluation_and_recovery() {
    section = "evaluation and recovery";
    struct Case { const char* expression;CalcReal expected; };
    const Case cases[] = {{"3==3",1},{"3!=3",0},{"4>3",1},{"3>=4",0},{"3<4",1},{"3<=3",1},
                          {"1 and 0",0},{"0 or 2",1},{"1 xor 1",0},{"not(0)",1}};
    for (const Case& fixture : cases) {
        fresh();type(fixture.expression);render();
        check(std::strcmp(calc_debug_home_expression(),fixture.expression) == 0,"physical comparison/logic text matches its displayed syntax");
        press(Key::Enter);
        check(calc_debug_home_expression()[0] == '\0' && saved_answer() == fixture.expected,
              "actual-key comparison or Boolean expression evaluates to the expected truth value");
    }
    fresh();type("A=7");press(Key::Enter);type("A==7");press(Key::Enter);
    check(saved_answer() == 1,"TEST equality compares a stored variable without replacing assignment syntax");
    type("A");press(Key::Enter);check(saved_answer() == 7,"comparison leaves the stored variable unchanged");
    fresh();fill_piecewise("1/0","0","2","1");render();save_frame("piecewise-lazy-home");press(Key::Enter);
    check(calc_debug_home_expression()[0] == '\0' && saved_answer() == 2,"unselected domain-invalid branch is skipped through actual keys");
    fill_piecewise("1","0","2","0");
    const Draft rejected = draft(Screen::Home);press(Key::Enter);render();save_frame("piecewise-no-match-error");
    check(std::strcmp(calc_debug_home_expression(),rejected.text) == 0 && saved_answer() == 2,
          "a no-match error retains the draft and prior Ans");
    press(Key::Clear);type("1<2");press(Key::Enter);
    check(calc_debug_home_expression()[0] == '\0' && saved_answer() == 1,"Clear recovers from conditional evaluation errors");
}

void non_home_workflows() {
    section = "non-Home routes";
    fresh();type("17");press(Key::YEquals);
    fill_piecewise("sqrt(X)","X>=0","sqrt(-X)","X<0");
    const Draft y = draft(Screen::YEquals);
    check(std::strcmp(y.text,"piecewise(sqrt(X),X>=0,sqrt(-X),X<0)") == 0,
          "Y= receives a lazy piecewise expression and comparisons");
    check(std::strcmp(calc_debug_home_expression(),"17") == 0,"Y= conditional editing leaves Home untouched");
    open_test();save();restore();press(Key::Graph);render();save_frame("piecewise-lazy-domain-graph");
    int left = 0,right = 0;
    for (int row = 20; row < kLcdHeight; ++row) for (int x = 0; x < kLcdWidth; ++x) {
        if (display.pixels[row*kLcdWidth+x] == Color(0xf800)) { if (x < 155) ++left;else if (x > 164) ++right; }
    }
    check(left > 40 && right > 40,"lazy-domain graph draws both real square-root branches after restart");
    const int evaluations = calc_debug_last_graph_evaluations();render();
    check(evaluations > 0 && calc_debug_last_graph_evaluations() == 0,"unchanged conditional graph reuses cached samples");
    press(Key::YEquals);check(same_draft(y,draft(Screen::YEquals)),"graph/editor round trip preserves text and insertion point");

    fresh();press(Key::Stat);fill_piecewise("1/0","0","3","1");save();restore();press(Key::Enter);
    const NumericList* list = calc_debug_list(0);
    check(list != nullptr && list->count == 1 && list->values[0] == 3,"Statistics evaluates and commits a restored conditional cell");
    for (int i = 1; i < kListCapacity; ++i) { press(Key::Digit1);press(Key::Enter); }
    press(Key::Second);press(Key::Math);
    check(calc_screen() == Screen::Statistics && calc_debug_list(0)->count == kListCapacity,
          "TEST at a full-list append row is rejected without corrupting the list");
    save();render();save_frame("piecewise-full-list-recovery");
    press(Key::Up);choose(0,0);press(Key::Clear);press(Key::Home);
    check(calc_screen() == Screen::Home,"full-list menu rejection remains recoverable");

    for (const char* equation : {"X==0=1","X!=0=0","X<=0=1","X>=0=1"}) {
        fresh();type("17");press(Key::Enter);open_editor(Screen::Solver);type(equation);
        save();restore();press(Key::Enter);
        check(saved_answer() == 0,"Solver ignores comparison pairs when locating its single equation separator");
        render();save_frame("solver-comparison-result");
        choose(0,0);render();
        int stale = 0;
        for (int row = 166; row < 183; ++row) for (int x = 8; x < kLcdWidth; ++x)
            stale += display.pixels[row*kLcdWidth+x] == Color(0x001f);
        check(stale == 0,"menu editing a solved equation removes its previous result status");
    }
}
}  // namespace

int main(int argc, char** argv) {
    bool menus_only = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i],"--menus-only") == 0) menus_only = true;
        else output_directory = argv[i];
    }
    insertion_and_capacity();menu_navigation_and_screens();
    if (!menus_only) { physical_evaluation_and_recovery();non_home_workflows(); }
    std::printf("Independent TEST/LOGIC UI review: %d checks, %d failures (%s)\n",checks,failures,
                sizeof(CalcReal) == sizeof(float) ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
