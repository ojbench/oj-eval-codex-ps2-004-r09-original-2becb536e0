#include <bits/stdc++.h>
using namespace std;

static string trim(const string &s) {
    size_t l = 0, r = s.size();
    while (l < r && isspace((unsigned char)s[l])) ++l;
    while (r > l && isspace((unsigned char)s[r - 1])) --r;
    return s.substr(l, r - l);
}

static vector<string> split_tab(const string &s) {
    vector<string> parts;
    string cur;
    for (char c : s) {
        if (c == '\t') {
            parts.push_back(cur);
            cur.clear();
        } else cur.push_back(c);
    }
    parts.push_back(cur);
    return parts;
}

static bool valid_id_like(const string &s) {
    if (s.empty() || s.size() > 30) return false;
    for (char c : s) if (!(isalnum((unsigned char)c) || c == '_')) return false;
    return true;
}

static bool valid_username(const string &s) {
    if (s.empty() || s.size() > 30) return false;
    for (char c : s) if (iscntrl((unsigned char)c)) return false;
    return true;
}

static bool valid_isbn(const string &s) {
    if (s.empty() || s.size() > 20) return false;
    for (char c : s) if (iscntrl((unsigned char)c)) return false;
    return true;
}

static bool valid_text_no_quote(const string &s, size_t mx = 60) {
    if (s.empty() || s.size() > mx) return false;
    for (char c : s) if (iscntrl((unsigned char)c) || c == '"') return false;
    return true;
}

static bool parse_int_strict(const string &s, int &value, bool positive, int maxv = INT_MAX) {
    if (s.empty()) return false;
    long long cur = 0;
    for (char c : s) {
        if (!isdigit((unsigned char)c)) return false;
        cur = cur * 10 + (c - '0');
        if (cur > maxv) return false;
    }
    if (positive && cur <= 0) return false;
    value = (int)cur;
    return true;
}

static bool parse_decimal_strict(const string &s, long double &value, bool positive) {
    if (s.empty() || s.size() > 13) return false;
    bool dot = false;
    int digits = 0;
    for (char c : s) {
        if (c == '.') {
            if (dot) return false;
            dot = true;
        } else if (isdigit((unsigned char)c)) {
            ++digits;
        } else return false;
    }
    if (!digits) return false;
    try { value = stold(s); } catch (...) { return false; }
    if (positive) return value > 0;
    return value >= 0;
}

static string money(long double x) {
    ostringstream out;
    out.setf(ios::fixed);
    out << setprecision(2) << (double)x;
    return out.str();
}

static size_t skip_spaces(const string &s, size_t pos) {
    while (pos < s.size() && s[pos] == ' ') ++pos;
    return pos;
}

static size_t next_space(const string &s, size_t pos) {
    while (pos < s.size() && s[pos] != ' ') ++pos;
    return pos;
}

static vector<string> split_simple(const string &s) {
    vector<string> res;
    size_t i = 0;
    while (i < s.size()) {
        i = skip_spaces(s, i);
        if (i >= s.size()) break;
        size_t j = next_space(s, i);
        res.push_back(s.substr(i, j - i));
        i = j;
    }
    return res;
}

static vector<string> split_preserving_quotes(const string &s, bool &ok) {
    vector<string> res;
    string cur;
    bool in_quote = false;
    for (char c : s) {
        if (c == '"') {
            in_quote = !in_quote;
            continue;
        }
        if (!in_quote && c == ' ') {
            if (!cur.empty()) {
                res.push_back(cur);
                cur.clear();
            }
        } else cur.push_back(c);
    }
    if (in_quote) ok = false;
    if (!cur.empty()) res.push_back(cur);
    return res;
}

static vector<string> split_keywords(const string &s) {
    vector<string> res;
    string cur;
    for (char c : s) {
        if (c == '|') {
            res.push_back(cur);
            cur.clear();
        } else cur.push_back(c);
    }
    res.push_back(cur);
    return res;
}

struct Account {
    string id, password, username;
    int privilege = 0;
};

struct Book {
    string isbn, name, author;
    vector<string> keywords;
    long double price = 0;
    int stock = 0;
};

struct Session {
    shared_ptr<Account> account;
    shared_ptr<Book> selected;
};

class Bookstore {
  public:
    Bookstore() {
        load();
        if (!accounts.count("root")) {
            auto root = make_shared<Account>();
            root->id = "root";
            root->password = "sjtu";
            root->username = "root";
            root->privilege = 7;
            accounts[root->id] = root;
            save_accounts();
        }
    }

    void run() {
        ios::sync_with_stdio(false);
        cin.tie(nullptr);

        string line;
        while (getline(cin, line)) {
            bool legal_spaces = true;
            for (char c : line) if (!(c == ' ' || (c >= 33 && c <= 126))) legal_spaces = false;
            if (!legal_spaces) {
                cout << "Invalid\n";
                continue;
            }
            string t = trim(line);
            if (t.empty()) continue;
            if (!execute(t)) cout << "Invalid\n";
        }
    }

  private:
    unordered_map<string, shared_ptr<Account>> accounts;
    map<string, shared_ptr<Book>> books;
    unordered_map<string, set<string>> by_name, by_author, by_keyword;
    vector<long double> transactions;
    vector<string> op_logs;
    vector<Session> login_stack;

    const string accounts_file = "accounts.tsv";
    const string books_file = "books.tsv";
    const string finance_file = "finance.tsv";
    const string logs_file = "logs.tsv";

    int current_privilege() const { return login_stack.empty() ? 0 : login_stack.back().account->privilege; }
    shared_ptr<Account> current_account() const { return login_stack.empty() ? nullptr : login_stack.back().account; }
    shared_ptr<Book> current_book() const { return login_stack.empty() ? nullptr : login_stack.back().selected; }

    void add_log(const string &s) { op_logs.push_back(s); }

    void index_book(const shared_ptr<Book> &b) {
        if (!b->name.empty()) by_name[b->name].insert(b->isbn);
        if (!b->author.empty()) by_author[b->author].insert(b->isbn);
        for (const auto &kw : b->keywords) by_keyword[kw].insert(b->isbn);
    }

    void deindex_book(const shared_ptr<Book> &b) {
        auto erase_key = [&](auto &idx, const string &key) {
            auto it = idx.find(key);
            if (it == idx.end()) return;
            it->second.erase(b->isbn);
            if (it->second.empty()) idx.erase(it);
        };
        if (!b->name.empty()) erase_key(by_name, b->name);
        if (!b->author.empty()) erase_key(by_author, b->author);
        for (const auto &kw : b->keywords) erase_key(by_keyword, kw);
    }

    void save_accounts() {
        ofstream out(accounts_file, ios::trunc);
        vector<string> ids;
        for (const auto &kv : accounts) ids.push_back(kv.first);
        sort(ids.begin(), ids.end());
        for (const auto &id : ids) {
            const auto &a = accounts[id];
            out << a->id << '\t' << a->password << '\t' << a->username << '\t' << a->privilege << '\n';
        }
    }

    void save_books() {
        ofstream out(books_file, ios::trunc);
        for (const auto &kv : books) {
            const auto &b = kv.second;
            out << b->isbn << '\t' << b->name << '\t' << b->author << '\t' << money(b->price) << '\t' << b->stock << '\t';
            for (size_t i = 0; i < b->keywords.size(); ++i) {
                if (i) out << '|';
                out << b->keywords[i];
            }
            out << '\n';
        }
    }

    void save_finance() {
        ofstream out(finance_file, ios::trunc);
        for (auto x : transactions) out << money(x) << '\n';
    }

    void save_logs() {
        ofstream out(logs_file, ios::trunc);
        for (const auto &s : op_logs) out << s << '\n';
    }

    void save_all() {
        save_accounts();
        save_books();
        save_finance();
        save_logs();
    }

    void load() {
        string line;
        ifstream in_a(accounts_file);
        while (getline(in_a, line)) {
            auto p = split_tab(line);
            if (p.size() != 4) continue;
            auto a = make_shared<Account>();
            a->id = p[0];
            a->password = p[1];
            a->username = p[2];
            a->privilege = stoi(p[3]);
            accounts[a->id] = a;
        }

        ifstream in_b(books_file);
        while (getline(in_b, line)) {
            auto p = split_tab(line);
            if (p.size() != 6) continue;
            auto b = make_shared<Book>();
            b->isbn = p[0];
            b->name = p[1];
            b->author = p[2];
            try {
                b->price = stold(p[3]);
                b->stock = stoi(p[4]);
            } catch (...) {
                continue;
            }
            if (!p[5].empty()) b->keywords = split_keywords(p[5]);
            books[b->isbn] = b;
            index_book(b);
        }

        ifstream in_f(finance_file);
        while (getline(in_f, line)) {
            if (line.empty()) continue;
            try { transactions.push_back(stold(line)); } catch (...) {}
        }

        ifstream in_l(logs_file);
        while (getline(in_l, line)) op_logs.push_back(line);
    }

    vector<shared_ptr<Book>> collect_all_books() const {
        vector<shared_ptr<Book>> res;
        for (const auto &kv : books) res.push_back(kv.second);
        return res;
    }

    vector<shared_ptr<Book>> collect_from_index(const unordered_map<string, set<string>> &idx, const string &key) const {
        vector<shared_ptr<Book>> res;
        auto it = idx.find(key);
        if (it == idx.end()) return res;
        for (const auto &isbn : it->second) {
            auto book_it = books.find(isbn);
            if (book_it != books.end()) res.push_back(book_it->second);
        }
        return res;
    }

    void print_books(vector<shared_ptr<Book>> res) const {
        if (res.empty()) {
            cout << '\n';
            return;
        }
        sort(res.begin(), res.end(), [](const auto &a, const auto &b) { return a->isbn < b->isbn; });
        for (const auto &b : res) {
            cout << b->isbn << '\t' << b->name << '\t' << b->author << '\t';
            for (size_t i = 0; i < b->keywords.size(); ++i) {
                if (i) cout << '|';
                cout << b->keywords[i];
            }
            cout << '\t' << money(b->price) << '\t' << b->stock << '\n';
        }
    }

    bool execute(const string &line) {
        size_t sp = line.find(' ');
        string cmd = (sp == string::npos) ? line : line.substr(0, sp);
        string rest = (sp == string::npos) ? "" : trim(line.substr(sp + 1));

        if (cmd == "exit" || cmd == "quit") return cmd_exit(rest);
        if (cmd == "su") return cmd_su(rest);
        if (cmd == "logout") return cmd_logout(rest);
        if (cmd == "register") return cmd_register(rest);
        if (cmd == "passwd") return cmd_passwd(rest);
        if (cmd == "useradd") return cmd_useradd(rest);
        if (cmd == "delete") return cmd_delete(rest);
        if (cmd == "show") return cmd_show(rest);
        if (cmd == "buy") return cmd_buy(rest);
        if (cmd == "select") return cmd_select(rest);
        if (cmd == "modify") return cmd_modify(rest);
        if (cmd == "import") return cmd_import(rest);
        if (cmd == "report") return cmd_report(rest);
        if (cmd == "log") return cmd_log(rest);
        return false;
    }

    bool cmd_exit(const string &rest) {
        if (!rest.empty()) return false;
        login_stack.clear();
        return true;
    }

    bool cmd_su(const string &rest) {
        auto tok = split_simple(rest);
        if (tok.size() != 1 && tok.size() != 2) return false;
        if (!valid_id_like(tok[0])) return false;
        auto it = accounts.find(tok[0]);
        if (it == accounts.end()) return false;
        auto target = it->second;
        if (tok.size() == 1) {
            if (current_privilege() <= target->privilege) return false;
        } else {
            if (!valid_id_like(tok[1]) || tok[1] != target->password) return false;
        }
        string actor = current_account() ? current_account()->id : "guest";
        login_stack.push_back({target, nullptr});
        add_log(actor + "\tsu " + tok[0]);
        save_logs();
        return true;
    }

    bool cmd_logout(const string &rest) {
        if (!rest.empty() || login_stack.empty()) return false;
        add_log(current_account()->id + "\tlogout");
        login_stack.pop_back();
        save_logs();
        return true;
    }

    bool cmd_register(const string &rest) {
        size_t p1 = skip_spaces(rest, 0);
        if (p1 == rest.size()) return false;
        size_t p2 = next_space(rest, p1);
        size_t p3 = skip_spaces(rest, p2);
        if (p3 == rest.size()) return false;
        size_t p4 = next_space(rest, p3);
        size_t p5 = skip_spaces(rest, p4);
        if (p5 > rest.size()) return false;
        string id = rest.substr(p1, p2 - p1);
        string pw = rest.substr(p3, p4 - p3);
        string username = trim(rest.substr(p5));
        if (!valid_id_like(id) || !valid_id_like(pw) || !valid_username(username)) return false;
        if (accounts.count(id)) return false;
        auto a = make_shared<Account>();
        a->id = id;
        a->password = pw;
        a->username = username;
        a->privilege = 1;
        accounts[id] = a;
        add_log(id + "\tregister");
        save_accounts();
        save_logs();
        return true;
    }

    bool cmd_passwd(const string &rest) {
        auto tok = split_simple(rest);
        if (tok.size() != 2 && tok.size() != 3) return false;
        if (!valid_id_like(tok[0])) return false;
        auto it = accounts.find(tok[0]);
        if (it == accounts.end()) return false;
        string newpw;
        if (tok.size() == 2) {
            if (current_privilege() != 7) return false;
            if (!valid_id_like(tok[1])) return false;
            newpw = tok[1];
        } else {
            if (!valid_id_like(tok[1]) || !valid_id_like(tok[2])) return false;
            if (it->second->password != tok[1]) return false;
            newpw = tok[2];
        }
        it->second->password = newpw;
        add_log((current_account() ? current_account()->id : string("guest")) + "\tpasswd " + tok[0]);
        save_accounts();
        save_logs();
        return true;
    }

    bool cmd_useradd(const string &rest) {
        if (current_privilege() < 3) return false;
        size_t p1 = skip_spaces(rest, 0);
        if (p1 == rest.size()) return false;
        size_t p2 = next_space(rest, p1);
        size_t p3 = skip_spaces(rest, p2);
        if (p3 == rest.size()) return false;
        size_t p4 = next_space(rest, p3);
        size_t p5 = skip_spaces(rest, p4);
        if (p5 == rest.size()) return false;
        size_t p6 = next_space(rest, p5);
        size_t p7 = skip_spaces(rest, p6);
        if (p7 > rest.size()) return false;
        string id = rest.substr(p1, p2 - p1);
        string pw = rest.substr(p3, p4 - p3);
        string pri_s = rest.substr(p5, p6 - p5);
        string username = trim(rest.substr(p7));
        int pri = 0;
        if (!valid_id_like(id) || !valid_id_like(pw) || !valid_username(username)) return false;
        if (!parse_int_strict(pri_s, pri, false)) return false;
        if (!(pri == 1 || pri == 3 || pri == 7)) return false;
        if (pri >= current_privilege()) return false;
        if (accounts.count(id)) return false;
        auto a = make_shared<Account>();
        a->id = id;
        a->password = pw;
        a->username = username;
        a->privilege = pri;
        accounts[id] = a;
        add_log(current_account()->id + "\tuseradd " + id);
        save_accounts();
        save_logs();
        return true;
    }

    bool cmd_delete(const string &rest) {
        if (current_privilege() != 7) return false;
        auto tok = split_simple(rest);
        if (tok.size() != 1 || !valid_id_like(tok[0])) return false;
        auto it = accounts.find(tok[0]);
        if (it == accounts.end()) return false;
        for (const auto &s : login_stack) if (s.account->id == tok[0]) return false;
        accounts.erase(it);
        add_log(current_account()->id + "\tdelete " + tok[0]);
        save_accounts();
        save_logs();
        return true;
    }

    bool cmd_show_finance_arg(const string &rest_after_finance) {
        if (current_privilege() != 7) return false;
        if (rest_after_finance.empty()) {
            long double income = 0, expense = 0;
            for (auto x : transactions) {
                if (x >= 0) income += x;
                else expense += -x;
            }
            cout << "+ " << money(income) << " - " << money(expense) << '\n';
            return true;
        }
        int cnt = 0;
        if (!parse_int_strict(rest_after_finance, cnt, false)) return false;
        if (cnt == 0) {
            cout << '\n';
            return true;
        }
        if (cnt > (int)transactions.size()) return false;
        long double income = 0, expense = 0;
        for (int i = (int)transactions.size() - cnt; i < (int)transactions.size(); ++i) {
            if (transactions[i] >= 0) income += transactions[i];
            else expense += -transactions[i];
        }
        cout << "+ " << money(income) << " - " << money(expense) << '\n';
        return true;
    }

    bool cmd_show(const string &rest) {
        if (rest == "finance") return cmd_show_finance_arg("");
        if (rest.rfind("finance ", 0) == 0) return cmd_show_finance_arg(trim(rest.substr(8)));
        if (current_privilege() < 1) return false;
        if (rest.empty()) {
            print_books(collect_all_books());
            return true;
        }
        if (rest.rfind("-ISBN=", 0) == 0) {
            string v = rest.substr(6);
            if (!valid_isbn(v)) return false;
            auto it = books.find(v);
            vector<shared_ptr<Book>> res;
            if (it != books.end()) res.push_back(it->second);
            print_books(res);
            return true;
        }
        bool ok = true;
        auto tok = split_preserving_quotes(rest, ok);
        if (!ok || tok.size() != 1) return false;
        string arg = tok[0];
        if (arg.rfind("-name=", 0) == 0) {
            string v = arg.substr(6);
            if (!valid_text_no_quote(v)) return false;
            print_books(collect_from_index(by_name, v));
            return true;
        }
        if (arg.rfind("-author=", 0) == 0) {
            string v = arg.substr(8);
            if (!valid_text_no_quote(v)) return false;
            print_books(collect_from_index(by_author, v));
            return true;
        }
        if (arg.rfind("-keyword=", 0) == 0) {
            string v = arg.substr(9);
            if (!valid_text_no_quote(v) || v.find('|') != string::npos) return false;
            print_books(collect_from_index(by_keyword, v));
            return true;
        }
        return false;
    }

    bool cmd_buy(const string &rest) {
        if (current_privilege() < 1) return false;
        auto tok = split_simple(rest);
        if (tok.size() != 2) return false;
        if (!valid_isbn(tok[0])) return false;
        int quantity = 0;
        if (!parse_int_strict(tok[1], quantity, true)) return false;
        auto it = books.find(tok[0]);
        if (it == books.end() || it->second->stock < quantity) return false;
        long double total = it->second->price * quantity;
        it->second->stock -= quantity;
        transactions.push_back(total);
        add_log(current_account()->id + "\tbuy " + tok[0] + " " + tok[1]);
        save_books();
        save_finance();
        save_logs();
        cout << money(total) << '\n';
        return true;
    }

    bool cmd_select(const string &rest) {
        if (current_privilege() < 3) return false;
        auto tok = split_simple(rest);
        if (tok.size() != 1 || !valid_isbn(tok[0])) return false;
        auto it = books.find(tok[0]);
        shared_ptr<Book> b;
        if (it == books.end()) {
            b = make_shared<Book>();
            b->isbn = tok[0];
            books[b->isbn] = b;
            save_books();
        } else b = it->second;
        login_stack.back().selected = b;
        add_log(current_account()->id + "\tselect " + tok[0]);
        save_logs();
        return true;
    }

    bool cmd_modify(const string &rest) {
        if (current_privilege() < 3 || !current_book()) return false;
        bool ok = true;
        auto tok = split_preserving_quotes(rest, ok);
        if (!ok || tok.empty()) return false;
        map<string, string> params;
        for (const auto &item : tok) {
            size_t eq = item.find('=');
            if (eq == string::npos || eq == 0) return false;
            string key = item.substr(0, eq);
            string val = item.substr(eq + 1);
            if (!params.emplace(key, val).second) return false;
        }
        auto b = current_book();
        string nisbn = b->isbn, nname = b->name, nauthor = b->author;
        vector<string> nkw = b->keywords;
        long double nprice = b->price;
        bool isbn_changed = false;
        for (const auto &kv : params) {
            const string &k = kv.first;
            const string &v = kv.second;
            if (k == "-ISBN") {
                if (!valid_isbn(v) || v == b->isbn || books.count(v)) return false;
                nisbn = v;
                isbn_changed = true;
            } else if (k == "-name") {
                if (!valid_text_no_quote(v)) return false;
                nname = v;
            } else if (k == "-author") {
                if (!valid_text_no_quote(v)) return false;
                nauthor = v;
            } else if (k == "-keyword") {
                if (!valid_text_no_quote(v)) return false;
                nkw = split_keywords(v);
                set<string> uniq(nkw.begin(), nkw.end());
                if (uniq.size() != nkw.size()) return false;
                for (const auto &x : nkw) if (x.empty()) return false;
            } else if (k == "-price") {
                if (!parse_decimal_strict(v, nprice, false)) return false;
            } else return false;
        }
        deindex_book(b);
        if (isbn_changed) {
            books.erase(b->isbn);
            b->isbn = nisbn;
            books[b->isbn] = b;
        }
        b->name = nname;
        b->author = nauthor;
        b->keywords = nkw;
        b->price = nprice;
        index_book(b);
        add_log(current_account()->id + "\tmodify " + b->isbn);
        save_books();
        save_logs();
        return true;
    }

    bool cmd_import(const string &rest) {
        if (current_privilege() < 3 || !current_book()) return false;
        auto tok = split_simple(rest);
        if (tok.size() != 2) return false;
        int quantity = 0;
        long double total_cost = 0;
        if (!parse_int_strict(tok[0], quantity, true)) return false;
        if (!parse_decimal_strict(tok[1], total_cost, true)) return false;
        current_book()->stock += quantity;
        transactions.push_back(-total_cost);
        add_log(current_account()->id + "\timport " + tok[0] + " " + tok[1]);
        save_books();
        save_finance();
        save_logs();
        return true;
    }

    bool cmd_report(const string &rest) {
        if (current_privilege() != 7) return false;
        if (rest == "finance") {
            long double income = 0, expense = 0;
            for (auto x : transactions) {
                if (x >= 0) income += x;
                else expense += -x;
            }
            cout << "Finance Report\n+ " << money(income) << " - " << money(expense) << '\n';
            return true;
        }
        if (rest == "employee") {
            map<string, int> cnt;
            for (const auto &s : op_logs) {
                auto p = s.find('\t');
                if (p != string::npos) cnt[s.substr(0, p)]++;
            }
            cout << "Employee Report\n";
            for (const auto &kv : cnt) cout << kv.first << ' ' << kv.second << '\n';
            return true;
        }
        return false;
    }

    bool cmd_log(const string &rest) {
        if (current_privilege() != 7 || !rest.empty()) return false;
        cout << "Log\n";
        for (const auto &s : op_logs) cout << s << '\n';
        return true;
    }
};

int main() {
    Bookstore system;
    system.run();
    return 0;
}
