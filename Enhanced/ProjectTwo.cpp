//============================================================================
// Name        : ProjectTwo.cpp
// Author      : Michael Miller
// Version     : 2.0 (CS 499 Enhancement Two: Algorithms and Data Structures)
// Description : ABCU Advising Assistance Program. Loads course data from a
//               CSV file, validates it, and lets advisors list every course
//               in order, look up a single course, and see a course's full
//               prerequisite chain.
//
//               Version 2.0 replaces the original vector with structures that
//               fit how the program is actually used:
//                 - A custom hash table (separate chaining, resizes at a 0.75
//                   load factor) for O(1) average course lookups, replacing an
//                   O(n) linear search.
//                 - A custom AVL tree (self-balancing BST) for sorted output in
//                   O(n), replacing a copy-and-sort on every request
//                   (O(n log n) time and O(n) extra memory each time).
//                 - Depth-first search over the prerequisite graph to print a
//                   full prerequisite chain in a valid order (O(V + E)) and to
//                   detect and reject circular prerequisites at load time.
//                 - A built-in benchmark that times the original vector design
//                   against the new structures on a large generated data set.
//============================================================================

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <list>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

//============================================================================
// Menu options (named constants instead of literal values in the menu loop)
//============================================================================

const string OPTION_LOAD = "1";
const string OPTION_PRINT_LIST = "2";
const string OPTION_PRINT_COURSE = "3";
const string OPTION_PREREQ_CHAIN = "4";
const string OPTION_BENCHMARK = "5";
const string OPTION_EXIT = "9";

const string NO_DATA_MESSAGE = "No course data loaded. Please choose option 1 first.";

//============================================================================
// Course data structure
//============================================================================

// Holds the data parsed from a single line of the course file.
struct Course {
    string courseNumber;             // unique identifier, e.g. CSCI300 (stored uppercase)
    string title;                    // course name
    vector<string> prerequisites;    // zero or more prerequisite course numbers (uppercase)
};

//============================================================================
// Helper functions
//============================================================================

// Remove leading/trailing spaces, tabs, and carriage returns from a field.
string trim(const string& text) {
    const string whitespace = " \t\r\n";
    size_t start = text.find_first_not_of(whitespace);
    if (start == string::npos) {
        return "";
    }
    size_t end = text.find_last_not_of(whitespace);
    return text.substr(start, end - start + 1);
}

// Convert a string to uppercase. Course numbers are normalized to uppercase
// both when they are loaded and when a user searches, so matching is always
// case-insensitive. (Version 1.0 only uppercased the search input.)
string toUpper(string text) {
    transform(text.begin(), text.end(), text.begin(),
        [](unsigned char c) { return static_cast<char>(toupper(c)); });
    return text;
}

// Split one comma-separated line into trimmed fields.
vector<string> splitLine(const string& line) {
    vector<string> fields;
    stringstream lineStream(line);
    string field;
    while (getline(lineStream, field, ',')) {
        fields.push_back(trim(field));
    }
    return fields;
}

// Prints a list of course numbers separated by commas, or "None" if empty.
void printNumberList(const vector<string>& numbers) {
    if (numbers.empty()) {
        cout << "None";
        return;
    }
    for (size_t i = 0; i < numbers.size(); ++i) {
        cout << numbers[i];
        if (i + 1 < numbers.size()) {
            cout << ", ";
        }
    }
}

//============================================================================
// CourseHashTable: separate-chaining hash table keyed by course number
//============================================================================
//
// Average case: insert and find are O(1). Worst case (every key in one
// bucket) is O(n), which a good hash function and resizing make unlikely.
// Buckets are linked lists, and resizing moves list nodes with splice, so a
// Course never changes address once inserted. That lets the AVL tree safely
// keep pointers to the records stored here, so each course is stored once.

class CourseHashTable {
public:
    CourseHashTable() : buckets(INITIAL_BUCKET_COUNT), itemCount(0) {}

    // Inserts a course. Returns false (and changes nothing) if the course
    // number is already in the table.
    bool insert(const Course& course) {
        if (find(course.courseNumber) != nullptr) {
            return false;
        }
        // Grow before the load factor would pass the limit.
        if (static_cast<double>(itemCount + 1) / buckets.size() > MAX_LOAD_FACTOR) {
            rehash(nextPrime(buckets.size() * 2 + 1));
        }
        buckets[bucketIndex(course.courseNumber, buckets.size())].push_back(course);
        ++itemCount;
        return true;
    }

    // Returns a pointer to the course, or nullptr if it is not in the table.
    const Course* find(const string& courseNumber) const {
        const list<Course>& bucket = buckets[bucketIndex(courseNumber, buckets.size())];
        for (const Course& course : bucket) {
            if (course.courseNumber == courseNumber) {
                return &course;
            }
        }
        return nullptr;
    }

    void clear() {
        buckets.assign(INITIAL_BUCKET_COUNT, list<Course>());
        itemCount = 0;
    }

    size_t size() const { return itemCount; }
    size_t bucketCount() const { return buckets.size(); }
    double loadFactor() const { return static_cast<double>(itemCount) / buckets.size(); }

    // Length of the longest chain, a quick measure of how evenly keys spread.
    size_t longestChain() const {
        size_t longest = 0;
        for (const list<Course>& bucket : buckets) {
            longest = max(longest, bucket.size());
        }
        return longest;
    }

private:
    static const size_t INITIAL_BUCKET_COUNT = 17;   // prime, spreads keys well
    static constexpr double MAX_LOAD_FACTOR = 0.75;

    vector<list<Course>> buckets;
    size_t itemCount;

    // FNV-1a hash: simple, fast, and spreads similar strings (CSCI100,
    // CSCI101, ...) across buckets well.
    static size_t bucketIndex(const string& key, size_t bucketTotal) {
        uint64_t hash = 14695981039346656037ULL;
        for (unsigned char c : key) {
            hash ^= c;
            hash *= 1099511628211ULL;
        }
        return static_cast<size_t>(hash % bucketTotal);
    }

    static bool isPrime(size_t n) {
        if (n < 2) return false;
        for (size_t d = 2; d * d <= n; ++d) {
            if (n % d == 0) return false;
        }
        return true;
    }

    static size_t nextPrime(size_t n) {
        while (!isPrime(n)) {
            ++n;
        }
        return n;
    }

    // Moves every node into a larger bucket array. splice relinks the existing
    // list nodes instead of copying them, so course addresses never change.
    void rehash(size_t newBucketCount) {
        vector<list<Course>> newBuckets(newBucketCount);
        for (list<Course>& oldBucket : buckets) {
            while (!oldBucket.empty()) {
                size_t index = bucketIndex(oldBucket.front().courseNumber, newBucketCount);
                newBuckets[index].splice(newBuckets[index].end(), oldBucket, oldBucket.begin());
            }
        }
        buckets.swap(newBuckets);
    }
};

//============================================================================
// CourseAVLTree: self-balancing binary search tree ordered by course number
//============================================================================
//
// Insert is O(log n) and an in-order traversal visits every course in sorted
// order in O(n). A plain BST was rejected on purpose: course files are often
// already sorted, and inserting sorted keys into a plain BST builds a chain
// with O(n) height, making every operation O(n). AVL rotations keep the
// height O(log n) no matter what order the file is in.

class CourseAVLTree {
public:
    CourseAVLTree() : root(nullptr), nodeCount(0) {}
    ~CourseAVLTree() { destroy(root); }

    // The tree owns its nodes, so copying is disabled to avoid double deletes.
    CourseAVLTree(const CourseAVLTree&) = delete;
    CourseAVLTree& operator=(const CourseAVLTree&) = delete;

    // Adds a pointer to a course that is stored in the hash table.
    void insert(const Course* course) {
        root = insert(root, course);
        ++nodeCount;
    }

    // Calls visit on every course in ascending course-number order.
    void inOrder(const function<void(const Course&)>& visit) const {
        inOrder(root, visit);
    }

    void clear() {
        destroy(root);
        root = nullptr;
        nodeCount = 0;
    }

    int height() const { return heightOf(root); }
    size_t size() const { return nodeCount; }

private:
    struct Node {
        const Course* course;
        Node* left;
        Node* right;
        int height;
        explicit Node(const Course* c) : course(c), left(nullptr), right(nullptr), height(1) {}
    };

    Node* root;
    size_t nodeCount;

    static int heightOf(const Node* node) { return node == nullptr ? 0 : node->height; }

    static void updateHeight(Node* node) {
        node->height = 1 + max(heightOf(node->left), heightOf(node->right));
    }

    static int balanceOf(const Node* node) {
        return node == nullptr ? 0 : heightOf(node->left) - heightOf(node->right);
    }

    // Right rotation: the left child x becomes the new subtree root, the old
    // root y becomes x's right child, and x's old right subtree moves to y's left.
    static Node* rotateRight(Node* y) {
        Node* x = y->left;
        y->left = x->right;
        x->right = y;
        updateHeight(y);
        updateHeight(x);
        return x;
    }

    // Left rotation: the mirror image. The right child y becomes the new root,
    // the old root x becomes y's left child, and y's old left subtree moves to x's right.
    static Node* rotateLeft(Node* x) {
        Node* y = x->right;
        x->right = y->left;
        y->left = x;
        updateHeight(x);
        updateHeight(y);
        return y;
    }

    // Standard recursive BST insert, then rebalance on the way back up.
    static Node* insert(Node* node, const Course* course) {
        if (node == nullptr) {
            return new Node(course);
        }
        const string& key = course->courseNumber;
        if (key < node->course->courseNumber) {
            node->left = insert(node->left, course);
        }
        else {
            node->right = insert(node->right, course);
        }

        updateHeight(node);
        int balance = balanceOf(node);

        if (balance > 1) {
            // Left heavy. Left-Right case needs an extra rotation first.
            if (key >= node->left->course->courseNumber) {
                node->left = rotateLeft(node->left);
            }
            return rotateRight(node);
        }
        if (balance < -1) {
            // Right heavy. Right-Left case needs an extra rotation first.
            if (key < node->right->course->courseNumber) {
                node->right = rotateRight(node->right);
            }
            return rotateLeft(node);
        }
        return node;
    }

    static void inOrder(const Node* node, const function<void(const Course&)>& visit) {
        if (node == nullptr) {
            return;
        }
        inOrder(node->left, visit);
        visit(*node->course);
        inOrder(node->right, visit);
    }

    static void destroy(Node* node) {
        if (node == nullptr) {
            return;
        }
        destroy(node->left);
        destroy(node->right);
        delete node;
    }
};

//============================================================================
// Loading and validation (split out of the original 80-line loadCourses)
//============================================================================

// Step 1: read every non-blank line of the file into rows of fields.
bool readRows(const string& fileName, vector<vector<string>>& rows) {
    ifstream file(fileName);
    if (!file.is_open()) {
        cout << "Error: could not open file \"" << fileName << "\"." << endl;
        return false;
    }
    string line;
    while (getline(file, line)) {
        if (!trim(line).empty()) {
            rows.push_back(splitLine(line));
        }
    }
    return true;
}

// Step 2: apply the original per-line checks (field count, missing number or
// title, duplicates, prerequisites that do not exist) and keep valid lines.
// Course numbers and prerequisites are normalized to uppercase here.
vector<Course> validateRows(const vector<vector<string>>& rows) {
    set<string> courseNumbers;
    for (const vector<string>& tokens : rows) {
        if (!tokens.empty() && !tokens[0].empty()) {
            courseNumbers.insert(toUpper(tokens[0]));
        }
    }

    vector<Course> valid;
    set<string> seenNumbers;
    for (const vector<string>& tokens : rows) {
        if (tokens.size() < 2) {
            cout << "Format error: a line has fewer than two fields." << endl;
            continue;
        }

        bool isValid = true;
        Course course;
        course.courseNumber = toUpper(tokens[0]);
        course.title = tokens[1];

        if (course.courseNumber.empty()) {
            cout << "Format error: a line is missing its course number." << endl;
            isValid = false;
        }
        if (course.title.empty()) {
            cout << "Format error: course " << course.courseNumber << " is missing its title." << endl;
            isValid = false;
        }
        if (seenNumbers.count(course.courseNumber) > 0) {
            cout << "Format error: course " << course.courseNumber << " is listed more than once." << endl;
            isValid = false;
        }
        for (size_t i = 2; i < tokens.size(); ++i) {
            if (tokens[i].empty()) {
                continue;
            }
            string prereq = toUpper(tokens[i]);
            if (courseNumbers.count(prereq) == 0) {
                cout << "Format error: prerequisite " << prereq << " for course "
                    << course.courseNumber << " does not exist in the file." << endl;
                isValid = false;
            }
            course.prerequisites.push_back(prereq);
        }

        if (isValid) {
            valid.push_back(course);
            seenNumbers.insert(course.courseNumber);
        }
    }
    return valid;
}

// Step 3 helper: depth-first search with three states. A prerequisite that is
// still "in progress" on the current path means the path loops back on itself,
// so every course from that point to the top of the path is part of a cycle.
// Runs in O(V + E) for V courses and E prerequisite links.
enum class VisitState { NotVisited, InProgress, Done };

void findCycles(const string& number, const map<string, const Course*>& byNumber,
    map<string, VisitState>& state, vector<string>& path, set<string>& inCycle) {
    state[number] = VisitState::InProgress;
    path.push_back(number);

    auto it = byNumber.find(number);
    if (it != byNumber.end()) {
        for (const string& prereq : it->second->prerequisites) {
            if (byNumber.count(prereq) == 0) {
                continue;
            }
            if (state[prereq] == VisitState::InProgress) {
                // Back edge found: mark every course on the loop.
                auto loopStart = find(path.begin(), path.end(), prereq);
                inCycle.insert(loopStart, path.end());
            }
            else if (state[prereq] == VisitState::NotVisited) {
                findCycles(prereq, byNumber, state, path, inCycle);
            }
        }
    }

    path.pop_back();
    state[number] = VisitState::Done;
}

// Step 3: reject courses with circular prerequisites (a student could never
// take them), then reject any course that depends on a rejected course, so
// every prerequisite that remains is a course a student can actually take.
vector<Course> removeCircularPrerequisites(const vector<Course>& courses) {
    map<string, const Course*> byNumber;
    for (const Course& course : courses) {
        byNumber[course.courseNumber] = &course;
    }

    map<string, VisitState> state;
    for (const Course& course : courses) {
        state[course.courseNumber] = VisitState::NotVisited;
    }

    set<string> inCycle;
    vector<string> path;
    for (const Course& course : courses) {
        if (state[course.courseNumber] == VisitState::NotVisited) {
            findCycles(course.courseNumber, byNumber, state, path, inCycle);
        }
    }

    set<string> rejected;
    for (const string& number : inCycle) {
        cout << "Format error: course " << number
            << " is part of a circular prerequisite chain." << endl;
        rejected.insert(number);
    }

    // Keep removing courses whose prerequisites were rejected until stable.
    bool changed = !rejected.empty();
    while (changed) {
        changed = false;
        for (const Course& course : courses) {
            if (rejected.count(course.courseNumber) > 0) {
                continue;
            }
            for (const string& prereq : course.prerequisites) {
                if (rejected.count(prereq) > 0) {
                    cout << "Format error: course " << course.courseNumber
                        << " depends on rejected course " << prereq << "." << endl;
                    rejected.insert(course.courseNumber);
                    changed = true;
                    break;
                }
            }
        }
    }

    vector<Course> kept;
    for (const Course& course : courses) {
        if (rejected.count(course.courseNumber) == 0) {
            kept.push_back(course);
        }
    }
    return kept;
}

//============================================================================
// CourseCatalog: the hash table and AVL tree working together
//============================================================================

class CourseCatalog {
public:
    // Loads a file. On success the previous data is replaced; if the file
    // cannot be opened the previous data is kept.
    bool loadFromFile(const string& fileName) {
        vector<vector<string>> rows;
        if (!readRows(fileName, rows)) {
            return false;
        }
        vector<Course> courses = removeCircularPrerequisites(validateRows(rows));

        clear();
        for (const Course& course : courses) {
            table.insert(course);
        }
        // Insert after the table is fully built. The tree stores pointers to
        // the table's records, so each course is only stored once.
        for (const Course& course : courses) {
            tree.insert(table.find(course.courseNumber));
        }

        cout << table.size() << " courses loaded." << endl;
        return true;
    }

    bool empty() const { return table.size() == 0; }

    // O(n): in-order traversal of the AVL tree, no sorting needed.
    void printCourseList() const {
        if (empty()) {
            cout << NO_DATA_MESSAGE << endl;
            return;
        }
        cout << "Here is a sample schedule:" << endl << endl;
        tree.inOrder([](const Course& course) {
            cout << course.courseNumber << ", " << course.title << endl;
        });
    }

    // O(1) average: hash table lookup instead of a linear search.
    void printCourse(const string& rawNumber) const {
        if (empty()) {
            cout << NO_DATA_MESSAGE << endl;
            return;
        }
        string number = toUpper(trim(rawNumber));
        const Course* course = table.find(number);
        if (course == nullptr) {
            cout << "Course " << number << " was not found." << endl;
            return;
        }
        cout << course->courseNumber << ", " << course->title << endl;
        cout << "Prerequisites: ";
        printNumberList(course->prerequisites);
        cout << endl;
    }

    // Prints every course a student must complete before this one, in an
    // order they could actually take them (each course after its own
    // prerequisites). Post-order DFS gives a topological order in O(V + E).
    void printPrerequisiteChain(const string& rawNumber) const {
        if (empty()) {
            cout << NO_DATA_MESSAGE << endl;
            return;
        }
        string number = toUpper(trim(rawNumber));
        const Course* course = table.find(number);
        if (course == nullptr) {
            cout << "Course " << number << " was not found." << endl;
            return;
        }

        vector<string> order;
        set<string> visited;
        for (const string& prereq : course->prerequisites) {
            collectPrerequisites(prereq, visited, order);
        }

        cout << course->courseNumber << ", " << course->title << endl;
        cout << "Full prerequisite chain (" << order.size() << " course"
            << (order.size() == 1 ? "" : "s") << ", in order): ";
        printNumberList(order);
        cout << endl;
    }

private:
    CourseHashTable table;
    CourseAVLTree tree;

    void clear() {
        tree.clear();     // clear the tree first: it points into the table
        table.clear();
    }

    // Visits a course's prerequisites before adding the course itself. The
    // visited set means shared prerequisites are only listed once. Cycles were
    // removed at load time, so this always terminates.
    void collectPrerequisites(const string& number, set<string>& visited,
        vector<string>& order) const {
        if (visited.count(number) > 0) {
            return;
        }
        visited.insert(number);
        const Course* course = table.find(number);
        if (course != nullptr) {
            for (const string& prereq : course->prerequisites) {
                collectPrerequisites(prereq, visited, order);
            }
        }
        order.push_back(number);
    }
};

//============================================================================
// Benchmark: original vector design vs. hash table + AVL tree
//============================================================================

// The original version 1.0 approach, kept only as a baseline for timing.
namespace baseline {
    const Course* linearFind(const vector<Course>& courses, const string& number) {
        for (const Course& course : courses) {
            if (course.courseNumber == number) {
                return &course;
            }
        }
        return nullptr;
    }

    // Returns the first course number of the sorted copy so the work cannot be
    // skipped by the compiler.
    string sortedCopy(const vector<Course>& courses) {
        vector<Course> copy = courses;   // version 1.0 copied the whole vector
        sort(copy.begin(), copy.end(), [](const Course& a, const Course& b) {
            return a.courseNumber < b.courseNumber;
        });
        return copy.empty() ? "" : copy.front().courseNumber;
    }
}

using Clock = chrono::steady_clock;

double elapsedMs(Clock::time_point start) {
    return chrono::duration<double, milli>(Clock::now() - start).count();
}

// Builds a large, valid, acyclic course set in shuffled order. Each course may
// only require courses with a smaller index, so there are no cycles.
vector<Course> generateCourses(size_t count, mt19937& rng) {
    vector<Course> courses;
    courses.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        ostringstream number;
        number << "BNCH" << setw(6) << setfill('0') << i;
        Course course;
        course.courseNumber = number.str();
        course.title = "Generated Course " + to_string(i);
        if (i > 0) {
            uniform_int_distribution<size_t> pick(0, i - 1);
            size_t prereqCount = min<size_t>(i, rng() % 3);
            for (size_t p = 0; p < prereqCount; ++p) {
                course.prerequisites.push_back(courses[pick(rng)].courseNumber);
            }
        }
        courses.push_back(course);
    }
    shuffle(courses.begin(), courses.end(), rng);
    return courses;
}

void runBenchmark() {
    const size_t COURSE_COUNT = 10000;
    const size_t LOOKUP_COUNT = 10000;
    const int SORTED_LIST_REQUESTS = 20;

    cout << "Generating " << COURSE_COUNT << " courses..." << endl;
    mt19937 rng(499);    // fixed seed so results are repeatable
    vector<Course> generated = generateCourses(COURSE_COUNT, rng);

    vector<string> lookups;
    uniform_int_distribution<size_t> pick(0, generated.size() - 1);
    for (size_t i = 0; i < LOOKUP_COUNT; ++i) {
        lookups.push_back(generated[pick(rng)].courseNumber);
    }

    // --- Build ---
    auto start = Clock::now();
    vector<Course> vectorCourses;
    for (const Course& course : generated) {
        vectorCourses.push_back(course);
    }
    double vectorBuildMs = elapsedMs(start);

    start = Clock::now();
    CourseHashTable table;
    CourseAVLTree tree;
    for (const Course& course : generated) {
        table.insert(course);
    }
    for (const Course& course : generated) {
        tree.insert(table.find(course.courseNumber));
    }
    double newBuildMs = elapsedMs(start);

    // --- Lookups ---
    size_t found = 0;
    start = Clock::now();
    for (const string& number : lookups) {
        if (baseline::linearFind(vectorCourses, number) != nullptr) ++found;
    }
    double vectorLookupMs = elapsedMs(start);

    start = Clock::now();
    for (const string& number : lookups) {
        if (table.find(number) != nullptr) ++found;
    }
    double hashLookupMs = elapsedMs(start);

    // --- Sorted list requests ---
    size_t sink = 0;
    start = Clock::now();
    for (int r = 0; r < SORTED_LIST_REQUESTS; ++r) {
        sink += baseline::sortedCopy(vectorCourses).size();
    }
    double vectorSortMs = elapsedMs(start);

    start = Clock::now();
    for (int r = 0; r < SORTED_LIST_REQUESTS; ++r) {
        tree.inOrder([&sink](const Course& course) { sink += course.courseNumber.size(); });
    }
    double treeTraverseMs = elapsedMs(start);

    // --- Balance check: insert keys in already-sorted order ---
    vector<Course> sortedInput = generated;
    sort(sortedInput.begin(), sortedInput.end(), [](const Course& a, const Course& b) {
        return a.courseNumber < b.courseNumber;
    });
    CourseAVLTree sortedTree;
    for (const Course& course : sortedInput) {
        sortedTree.insert(&course);
    }

    auto printRow = [](const string& label, double oldMs, double newMs) {
        cout << left << setw(34) << label
            << right << setw(12) << fixed << setprecision(3) << oldMs
            << setw(12) << newMs
            << setw(11) << setprecision(1) << (newMs > 0 ? oldMs / newMs : 0.0) << "x" << endl;
    };

    cout << endl << "Results for " << COURSE_COUNT << " courses (times in milliseconds):" << endl;
    cout << left << setw(34) << "Operation" << right << setw(12) << "Vector"
        << setw(12) << "Hash+AVL" << setw(12) << "Speedup" << endl;
    cout << string(70, '-') << endl;
    cout << left << setw(34) << "Build structures"
        << right << setw(12) << fixed << setprecision(3) << vectorBuildMs
        << setw(12) << newBuildMs << "   (one-time cost)" << endl;
    printRow(to_string(LOOKUP_COUNT) + " course lookups", vectorLookupMs, hashLookupMs);
    printRow(to_string(SORTED_LIST_REQUESTS) + " sorted list requests", vectorSortMs, treeTraverseMs);

    double idealHeight = log2(static_cast<double>(COURSE_COUNT + 1));
    cout << endl << "Hash table: " << table.size() << " courses in " << table.bucketCount()
        << " buckets, load factor " << setprecision(2) << table.loadFactor()
        << ", longest chain " << table.longestChain() << endl;
    cout << "AVL tree height (shuffled input): " << tree.height() << endl;
    cout << "AVL tree height (sorted input):   " << sortedTree.height()
        << "   (a plain BST would be " << COURSE_COUNT << "; minimum possible is "
        << static_cast<int>(ceil(idealHeight)) << ")" << endl;
    cout << "(Check values: " << found << " lookups found, " << sink << ")" << endl;
}

//============================================================================
// Main menu loop
//============================================================================

int main() {
    CourseCatalog catalog;
    string choice;

    cout << "Welcome to the course planner." << endl;

    while (true) {
        cout << endl;
        cout << "  1. Load Data Structure." << endl;
        cout << "  2. Print Course List." << endl;
        cout << "  3. Print Course." << endl;
        cout << "  4. Print Full Prerequisite Chain." << endl;
        cout << "  5. Run Performance Benchmark." << endl;
        cout << "  9. Exit" << endl;
        cout << endl;
        cout << "What would you like to do? ";

        if (!getline(cin, choice)) {
            break;    // input closed (end of file), exit cleanly
        }
        choice = trim(choice);

        if (choice == OPTION_LOAD) {
            string fileName;
            cout << "Enter the name of the course data file: ";
            getline(cin, fileName);
            catalog.loadFromFile(trim(fileName));
        }
        else if (choice == OPTION_PRINT_LIST) {
            catalog.printCourseList();
        }
        else if (choice == OPTION_PRINT_COURSE) {
            string number;
            cout << "What course do you want to know about? ";
            getline(cin, number);
            catalog.printCourse(number);
        }
        else if (choice == OPTION_PREREQ_CHAIN) {
            string number;
            cout << "Which course's prerequisite chain do you want to see? ";
            getline(cin, number);
            catalog.printPrerequisiteChain(number);
        }
        else if (choice == OPTION_BENCHMARK) {
            runBenchmark();
        }
        else if (choice == OPTION_EXIT) {
            cout << "Thank you for using the course planner!" << endl;
            break;
        }
        else {
            cout << choice << " is not a valid option." << endl;
        }
    }

    return 0;
}
