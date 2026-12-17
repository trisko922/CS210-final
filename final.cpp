// Campus Course Planner | CS 210 | C++17, standard library only
#include <algorithm>
#include <cctype>
#include <cstddef>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <list>
#include <memory>
#include <queue>
#include <set>
#include <sstream>
#include <stack>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

using namespace std;
using IDs = vector<string>;

string trim(const string& s) {
    auto first = s.find_first_not_of(" \t\r\n");
    if (first == string::npos) return "";
    return s.substr(first, s.find_last_not_of(" \t\r\n") - first + 1);
}
string lower(string s) {
    for (char& c : s) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}
string normalize(string s) {
    s = trim(s);
    for (char& c : s) c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
    return s;
}
IDs split(const string& s, char delimiter) {
    IDs out;
    size_t start = 0;
    do {
        size_t end = s.find(delimiter, start);
        out.push_back(trim(s.substr(start, end == string::npos ? end : end - start)));
        if (end == string::npos) break;
        start = end + 1;
    } while (true);
    return out;
}
template<class Range>
string join(const Range& items, const string& sep = ", ") {
    string result;
    for (const auto& item : items) {
        if (!result.empty()) result += sep;
        result += item;
    }
    return result.empty() ? "(none)" : result;
}

// Merge sort: stable sorting of a copy of course IDs or search results.
void mergeSort(IDs& a, IDs& temp, size_t lo, size_t hi) {
    if (hi - lo < 2) return;
    size_t mid = lo + (hi - lo) / 2;
    mergeSort(a, temp, lo, mid);
    mergeSort(a, temp, mid, hi);
    size_t i = lo, j = mid, k = lo;
    while (i < mid && j < hi)
        temp[k++] = (a[j] < a[i]) ? a[j++] : a[i++];
    while (i < mid) temp[k++] = a[i++];
    while (j < hi) temp[k++] = a[j++];
    for (k = lo; k < hi; ++k) a[k] = temp[k];
}
void sortIDs(IDs& a) {
    IDs temp(a.size());
    mergeSort(a, temp, 0, a.size());
}
bool binarySearch(const IDs& sorted, const string& key) {
    size_t lo = 0, hi = sorted.size();
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (sorted[mid] < key) lo = mid + 1;
        else hi = mid;
    }
    return lo < sorted.size() && sorted[lo] == key;
}

struct Course {
    string id, title, department, subject;
    IDs prerequisites;
};
struct Node {
    string name;
    vector<unique_ptr<Node>> children;
    explicit Node(string n) : name(move(n)) {}
    Node& child(const string& n) {
        for (auto& p : children) if (p->name == n) return *p;
        children.push_back(make_unique<Node>(n));
        return *children.back();
    }
    void print(ostream& out, size_t depth = 0) const {
        out << string(depth * 2, ' ') << name << '\n';
        for (const auto& p : children) p->print(out, depth + 1);
    }
};
class Catalog {
    unordered_map<string, Course> byID; // hash table: exact ID lookup
    IDs ordered;                      // dynamic array and binary-search index
    Node root{"Catalog"};
public:
    explicit Catalog(istream& input) {
        string line;
        size_t number = 0;
        while (getline(input, line)) {
            ++number; line = trim(line);
            if (line.empty() || line.front() == '#') continue;
            IDs f = split(line, '|');
            if (f.size() != 5 || f[0].empty() || f[1].empty() ||
                f[2].empty() || f[3].empty())
                throw runtime_error("Invalid catalog line " + to_string(number));
            Course c{normalize(f[0]), f[1], f[2], f[3], {}};
            if (!f[4].empty()) {
                unordered_set<string> seen;
                for (const auto& raw : split(f[4], ',')) {
                    string p = normalize(raw);
                    if (p.empty() || !seen.insert(p).second)
                        throw runtime_error("Empty or duplicate prerequisite at " + c.id);
                    c.prerequisites.push_back(p);
                }
            }
            string id = c.id;
            if (!byID.emplace(id, move(c)).second)
                throw runtime_error("Duplicate course ID: " + id);
            ordered.push_back(id);
        }
        if (input.bad()) throw runtime_error("Could not read catalog");
        if (ordered.empty()) throw runtime_error("Catalog is empty");
        sortIDs(ordered);
        for (const string& id : ordered) {
            const Course& c = get(id);
            root.child(c.department).child(c.subject).child(id + " - " + c.title);
        }
    }
    const Course& get(const string& id) const {
        auto it = byID.find(id);
        if (it == byID.end()) throw runtime_error("Unknown course: " + id);
        return it->second;
    }
    const IDs& ids() const { return ordered; }
    IDs search(string query) const {
        query = trim(query);
        if (query.empty()) throw runtime_error("Enter an ID or title keyword");
        string exact = normalize(query);
        if (binarySearch(ordered, exact)) return {exact};
        IDs results;
        string q = lower(query);
        for (const auto& entry : byID) {
            const Course& c = entry.second;
            if (lower(c.id).find(q) != string::npos ||
                lower(c.title).find(q) != string::npos)
                results.push_back(c.id);
        }
        sortIDs(results);
        return results;
    }
    void browse(ostream& out, string query) const {
        query = lower(trim(query));
        if (query.empty()) { root.print(out); return; }
        bool found = false;
        for (const auto& dept : root.children) {
            if (lower(dept->name).find(query) != string::npos) {
                dept->print(out); found = true;
            } else {
                for (const auto& subj : dept->children)
                    if (lower(subj->name).find(query) != string::npos) {
                        subj->print(out); found = true;
                    }
            }
        }
        if (!found) out << "No matching category.\n";
    }
};

class PrerequisiteGraph {
    unordered_map<string, IDs> incoming, outgoing;
public:
    explicit PrerequisiteGraph(const Catalog& catalog) {
        for (const string& id : catalog.ids()) {
            incoming[id] = catalog.get(id).prerequisites;
            outgoing[id] = {};
        }
        for (const string& id : catalog.ids())
            for (const string& p : incoming.at(id)) {
                if (!outgoing.count(p)) throw runtime_error("Unknown prerequisite " + p + " for " + id);
                outgoing.at(p).push_back(id);
            }
        // DFS color states check the entire graph before any plan is allowed.
        unordered_map<string, int> color;
        function<void(const string&)> visit = [&](const string& id) {
            if (color[id] == 1) throw runtime_error("Prerequisite cycle at " + id);
            if (color[id] == 2) return;
            color[id] = 1;
            for (const string& next : outgoing.at(id)) visit(next);
            color[id] = 2;
        };
        for (const string& id : catalog.ids()) visit(id);
    }
    const IDs& prerequisites(const string& id) const { return incoming.at(id); }
    IDs missing(const string& id, const unordered_set<string>& completed) const {
        IDs out;
        for (const string& p : prerequisites(id))
            if (!completed.count(p)) out.push_back(p);
        return out;
    }
    IDs chain(const string& target) const {
        // Postorder DFS on reverse edges: shared ancestors appear once.
        unordered_set<string> seen;
        IDs order;
        function<void(const string&)> visit = [&](const string& id) {
            if (!seen.insert(id).second) return;
            for (const string& p : incoming.at(id)) visit(p);
            order.push_back(id);
        };
        visit(target);
        return order;
    }
    IDs topological(const IDs& vertices) const {
        // Kahn's algorithm: FIFO queue of zero-indegree courses.
        unordered_map<string, size_t> indegree;
        queue<string> ready;
        for (const string& id : vertices) {
            indegree[id] = incoming.at(id).size();
            if (indegree[id] == 0) ready.push(id);
        }
        IDs result;
        while (!ready.empty()) {
            string id = ready.front(); ready.pop();
            result.push_back(id);
            for (const string& next : outgoing.at(id))
                if (--indegree.at(next) == 0) ready.push(next);
        }
        if (result.size() != vertices.size()) throw runtime_error("Prerequisite cycle");
        return result;
    }
};

class Plan {
    struct Edit { bool undoAdd; string id; size_t index; };
    list<string> courses; // doubly linked list, preserves user-selected order
    stack<Edit> history;  // last successful edit is undone first
public:
    const list<string>& items() const { return courses; }
    bool contains(const string& id) const {
        return find(courses.begin(), courses.end(), id) != courses.end();
    }
    void add(const string& id) {
        history.push({true, id, courses.size()});
        try { courses.push_back(id); }
        catch (...) { history.pop(); throw; }
    }
    void remove(const string& id) {
        auto it = find(courses.begin(), courses.end(), id);
        if (it == courses.end()) throw runtime_error("Course not in plan: " + id);
        history.push({false, id, static_cast<size_t>(distance(courses.begin(), it))});
        courses.erase(it);
    }
    string undo() {
        if (history.empty()) return "Nothing to undo.";
        const Edit& e = history.top();
        auto it = next(courses.begin(), static_cast<ptrdiff_t>(e.index));
        string result = "Undid change to " + e.id;
        if (e.undoAdd) courses.erase(it);
        else courses.insert(it, e.id);
        history.pop();
        return result;
    }
    void clearHistory() { while (!history.empty()) history.pop(); }
};

class Planner {
    Catalog catalog;
    PrerequisiteGraph graph;
    Plan plan;
    unordered_set<string> completed;
public:
    explicit Planner(istream& input) : catalog(input), graph(catalog) {}
    const Catalog& courses() const { return catalog; }
    const PrerequisiteGraph& prerequisites() const { return graph; }
    const Plan& semester() const { return plan; }
    void setCompleted(const IDs& ids) {
        unordered_set<string> proposed;
        for (const string& id : ids) { catalog.get(id); proposed.insert(id); }
        for (const string& id : plan.items())
            if (proposed.count(id) || !graph.missing(id, proposed).empty())
                throw runtime_error("Completed-course update conflicts with plan: " + id);
        completed = move(proposed);
        plan.clearHistory(); // prior inverse edits may violate the new completed set
    }
    string completedText() const {
        set<string> ordered(completed.begin(), completed.end());
        return join(ordered);
    }
    void add(const string& id) {
        catalog.get(id);
        if (completed.count(id) || plan.contains(id))
            throw runtime_error("Course already completed or planned: " + id);
        IDs missing = graph.missing(id, completed);
        if (!missing.empty()) throw runtime_error("Missing prerequisites: " + join(missing));
        plan.add(id);
    }
    void remove(const string& id) { plan.remove(id); }
    string undo() { return plan.undo(); }
    IDs eligible() const {
        // Build a temporary set to avoid scanning the linked list for every catalog ID.
        unordered_set<string> planned(plan.items().begin(), plan.items().end());
        IDs result;
        for (const string& id : catalog.ids())
            if (!completed.count(id) && !planned.count(id) && graph.missing(id, completed).empty())
                result.push_back(id);
        return result;
    }
};
void help(ostream& out) {
    out << "Commands: search <ID/title>, browse [category], completed [IDs], status,\n"
        << "eligible, add <ID>, remove <ID>, plan, chain <ID>, order, undo, help, quit\n"
        << "completed replaces prior completed courses (comma-separated); blank clears.\n";
}
void run(Planner& p, istream& input, ostream& out) {
    out << "Campus Course Planner (" << p.courses().ids().size() << " fictional courses)\n";
    help(out);
    string line;
    while (out << "> " << flush, getline(input, line)) {
        line = trim(line);
        size_t cut = line.find_first_of(" \t");
        string cmd = lower(line.substr(0, cut));
        string arg = cut == string::npos ? "" : trim(line.substr(cut + 1));
        string id = normalize(arg);
        try {
            if (cmd.empty()) continue;
            if (cmd == "quit") { out << "Goodbye.\n"; return; }
            if (cmd == "help") help(out);
            else if (cmd == "search") {
                IDs result = p.courses().search(arg);
                if (result.empty()) out << "No matching courses.\n";
                for (const string& key : result) {
                    const Course& c = p.courses().get(key);
                    out << c.id << " - " << c.title << " | prerequisites: " << join(c.prerequisites) << '\n';
                }
            } else if (cmd == "browse") p.courses().browse(out, arg);
            else if (cmd == "completed") {
                IDs ids;
                if (!arg.empty()) for (const string& raw : split(arg, ',')) ids.push_back(normalize(raw));
                p.setCompleted(ids);
                out << "Completed courses updated; undo history cleared.\n";
            } else if (cmd == "status") out << "Completed: " << p.completedText() << '\n';
            else if (cmd == "eligible") out << "Eligible: " << join(p.eligible()) << '\n';
            else if (cmd == "add") { p.add(id); out << "Added " << id << '\n'; }
            else if (cmd == "remove") { p.remove(id); out << "Removed " << id << '\n'; }
            else if (cmd == "plan") out << "Plan: " << join(p.semester().items()) << '\n';
            else if (cmd == "chain") {
                p.courses().get(id);
                out << "Completion order: " << join(p.prerequisites().chain(id), " -> ") << '\n';
            } else if (cmd == "order")
                out << "Catalog topological order: " << join(p.prerequisites().topological(p.courses().ids()), " -> ") << '\n';
            else if (cmd == "undo") out << p.undo() << '\n';
            else out << "Unknown command. Type help.\n";
        } catch (const exception& e) { out << "Error: " << e.what() << '\n'; }
    }
    out << "\nGoodbye.\n";
}

void require(bool condition, const string& message) {
    if (!condition) throw runtime_error(message);
}
template<class F> void rejects(F action, const string& expected) {
    try { action(); }
    catch (const exception& e) {
        require(string(e.what()).find(expected) != string::npos, "Wrong error: " + string(e.what()));
        return;
    }
    throw runtime_error("Expected rejection: " + expected);
}
int tests(const string& catalogText) {
    int passed = 0, total = 0;
    auto test = [&](const string& name, auto body) {
        ++total;
        try { istringstream data(catalogText); Planner p(data); body(p); ++passed; cout << "PASS " << name << '\n'; }
        catch (const exception& e) { cout << "FAIL " << name << ": " << e.what() << '\n'; }
    };
    test("catalog and exact binary search", [](Planner& p) {
        require(p.courses().ids().size() == 24, "course count");
        require(p.courses().search(" cs 210 ") == IDs{"CS 210"}, "exact lookup");
    });
    test("partial search and merge sort", [](Planner& p) {
        require(p.courses().search("programming") == (IDs{"CS 110","CS 120"}), "keyword order");
        require(p.courses().search("nonexistent").empty(), "empty search");
        IDs v{"C","A","B","A"}; sortIDs(v);
        require(v == (IDs{"A","A","B","C"}), "merge sort duplicates");
        require(!binarySearch(v,"D") && binarySearch(v,"A"), "binary search boundary");
    });
    test("recursive catalog tree browsing", [](Planner& p) {
        ostringstream out; p.courses().browse(out,"Computer Science");
        require(out.str().find("CS 210 - Data Structures") != string::npos &&
                out.str().find("ENG 100") == string::npos, "category filter");
    });
    test("missing prerequisite leaves undo empty", [](Planner& p) {
        rejects([&]{p.add("CS 210");}, "CS 110");
        require(p.semester().items().empty() && p.undo() == "Nothing to undo.", "state changed");
    });
    test("eligible, valid add and duplicate rejection", [](Planner& p) {
        p.setCompleted({"CS 110"}); IDs eligible = p.eligible();
        require(binarySearch(eligible,"CS 210"), "eligibility");
        p.add("CS 210"); rejects([&]{p.add("CS 210");}, "already");
        require(p.semester().items().size() == 1, "duplicate was added");
    });
    test("undo add, remove, and original position", [](Planner& p) {
        p.add("CS 110"); p.add("ENG 100"); p.add("MATH 100");
        p.remove("ENG 100"); p.undo();
        require(p.semester().items() == list<string>{"CS 110","ENG 100","MATH 100"}, "position");
        p.undo(); require(p.semester().items() == list<string>{"CS 110","ENG 100"}, "undo add");
    });
    test("DFS ancestor chain with shared prerequisites", [](Planner& p) {
        IDs c = p.prerequisites().chain("CS 310");
        require(c == (IDs{"CS 110","CS 210","CS 220","CS 120","CS 230","CS 310"}), "DAG chain");
    });
    test("Kahn FIFO topological order", [](Planner& p) {
        IDs order = p.prerequisites().topological(p.courses().ids());
        require(order.size() == 24 && unordered_set<string>(order.begin(), order.end()).size() == 24, "order size");
        unordered_map<string,size_t> position;
        for (size_t i=0;i<order.size();++i) position[order[i]]=i;
        for (const auto& id: order) for (const auto& pre: p.prerequisites().prerequisites(id))
            require(position.at(pre)<position.at(id),"edge reversed");
    });
    test("cycle detection", [](Planner&) {
        istringstream bad("A|A|D|S|B\nB|B|D|S|A\n");
        rejects([&]{Planner q(bad);}, "cycle");
    });
    test("unknown prerequisite and duplicate ID", [](Planner&) {
        istringstream bad("A|A|D|S|B\n"), dup("A|A|D|S|\nA|B|D|S|\n");
        rejects([&]{Planner q(bad);}, "Unknown prerequisite");
        rejects([&]{Planner q(dup);}, "Duplicate course ID");
    });
    test("same-semester prerequisite does not count", [](Planner& p) {
        p.add("CS 110"); rejects([&]{p.add("CS 210");}, "Missing prerequisites");
    });
    test("completed update is atomic and resets undo", [](Planner& p) {
        p.setCompleted({"CS 110"}); p.add("CS 210");
        rejects([&]{p.setCompleted({});}, "conflicts");
        require(p.completedText()=="CS 110","completed state changed");
        p.setCompleted({"CS 110","ENG 100"});
        require(p.undo()=="Nothing to undo." && p.semester().items().size()==1,"history reset");
    });
    test("unknown ID, remove missing, invalid catalog", [](Planner& p) {
        rejects([&]{p.add("NO 999");}, "Unknown course");
        rejects([&]{p.remove("ENG 100");}, "not in plan");
        istringstream bad("A|Title|D\n");
        rejects([&]{Planner q(bad);}, "Invalid catalog line");
    });
    test("CLI error recovery and normal exit", [](Planner& p) {
        istringstream in("add CS 210\ncompleted CS 110\nadd CS 210\nplan\nundo\nplan\nquit\n");
        ostringstream out; run(p,in,out);
        require(out.str().find("Error: Missing prerequisites: CS 110")!=string::npos &&
                out.str().find("Plan: CS 210")!=string::npos &&
                out.str().find("Plan: (none)")!=string::npos &&
                out.str().find("Goodbye.")!=string::npos,"CLI output");
    });
    cout << passed << "/" << total << " tests passed.\n";
    return passed == total ? 0 : 1;
}
int main(int argc, char* argv[]) {
    try {
        string path = "catalog.psv";
        bool selfTest = false;
        for (int i=1; i<argc; ++i) {
            string arg = argv[i];
            if (arg=="--test") selfTest=true;
            else if (arg=="--catalog" && i+1<argc) path=argv[++i];
            else throw runtime_error("Usage: planner [--catalog FILE] [--test]");
        }
        ifstream file(path);
        if (!file) throw runtime_error("Cannot open catalog: " + path);
        if (selfTest) { ostringstream content; content << file.rdbuf(); return tests(content.str()); }
        Planner planner(file);
        run(planner,cin,cout);
        return 0;
    } catch (const exception& e) { cerr << "Fatal: " << e.what() << '\n'; return 1; }
}
