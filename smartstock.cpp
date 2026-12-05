// SmartStock - Intelligent Inventory Prediction for Local Shops
// Console application in C++17
// Build:  g++ -std=c++17 -O2 -o smartstock smartstock.cpp
// Run:    ./smartstock

#include <algorithm>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

static const string DATA_FILE = "smartstock_data.txt";

struct Sale {
    int qty;
    double amount;
    long long time;  // unix seconds
};

struct Product {
    int id;
    string name;
    int stock;
    int threshold;
    double price;
    vector<Sale> sales;

    int totalSold() const {
        int t = 0;
        for (const auto &s : sales) t += s.qty;
        return t;
    }

    // Average daily sales = total sold / days since first sale (min 1 day)
    double avgDaily() const {
        if (sales.empty()) return 0.0;
        long long first = sales[0].time;
        for (const auto &s : sales) first = min(first, s.time);
        double days = max(1.0, double(nowSec() - first) / 86400.0);
        return totalSold() / days;
    }

    // Estimated coverage in days; negative means "not available"
    double coverage() const {
        double a = avgDaily();
        return a > 0 ? stock / a : -1.0;
    }

    bool isLow() const { return stock <= threshold; }

    static long long nowSec() {
        return chrono::duration_cast<chrono::seconds>(
                   chrono::system_clock::now().time_since_epoch())
            .count();
    }
};

class Inventory {
public:
    vector<Product> products;

    Inventory() {
        if (!load()) resetDemo();
    }

    void resetDemo() {
        products = {
            {1, "Rice 1 kg", 80, 15, 60, {}},
            {2, "Wheat Flour 1 kg", 12, 15, 45, {}},
            {3, "Cooking Oil 1 L", 35, 8, 140, {}},
            {4, "Sugar 1 kg", 50, 10, 42, {}},
        };
        save();
    }

    int nextId() const {
        int m = 0;
        for (const auto &p : products) m = max(m, p.id);
        return m + 1;
    }

    Product *findById(int id) {
        for (auto &p : products)
            if (p.id == id) return &p;
        return nullptr;
    }

    bool exists(const string &name) const {
        string n = lower(name);
        for (const auto &p : products)
            if (lower(p.name) == n) return true;
        return false;
    }

    static string lower(string s) {
        transform(s.begin(), s.end(), s.begin(),
                  [](unsigned char c) { return tolower(c); });
        return s;
    }

    // ---- persistence ----
    void save() const {
        ofstream out(DATA_FILE);
        for (const auto &p : products) {
            out << "P|" << p.id << '|' << p.name << '|' << p.stock << '|'
                << p.threshold << '|' << p.price << '\n';
            for (const auto &s : p.sales)
                out << "S|" << s.qty << '|' << s.amount << '|' << s.time << '\n';
        }
    }

    bool load() {
        ifstream in(DATA_FILE);
        if (!in) return false;
        products.clear();
        string line;
        while (getline(in, line)) {
            vector<string> f;
            string tok;
            stringstream ss(line);
            while (getline(ss, tok, '|')) f.push_back(tok);
            try {
                if (f.size() == 6 && f[0] == "P") {
                    products.push_back({stoi(f[1]), f[2], stoi(f[3]),
                                        stoi(f[4]), stod(f[5]), {}});
                } else if (f.size() == 4 && f[0] == "S" && !products.empty()) {
                    products.back().sales.push_back(
                        {stoi(f[1]), stod(f[2]), stoll(f[3])});
                }
            } catch (...) {
                return false;
            }
        }
        return !products.empty();
    }
};

// ---------- input helpers ----------
static string readLine(const string &prompt) {
    cout << prompt;
    string s;
    if (!getline(cin, s)) {
        cout << "\n";
        exit(0);
    }
    return s;
}

static string trim(const string &s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static bool readInt(const string &prompt, int lo, int hi, int &out) {
    string s = trim(readLine(prompt));
    try {
        size_t pos;
        long v = stol(s, &pos);
        if (pos != s.size() || v < lo || v > hi) throw 1;
        out = int(v);
        return true;
    } catch (...) {
        cout << "  Invalid input. Enter a whole number between " << lo
             << " and " << hi << ".\n";
        return false;
    }
}

static bool readDouble(const string &prompt, double &out) {
    string s = trim(readLine(prompt));
    try {
        size_t pos;
        double v = stod(s, &pos);
        if (pos != s.size() || v < 0) throw 1;
        out = v;
        return true;
    } catch (...) {
        cout << "  Invalid input. Enter a non-negative number.\n";
        return false;
    }
}

static string fmtTime(long long t) {
    time_t tt = (time_t)t;
    char buf[32];
    strftime(buf, sizeof buf, "%d-%m-%Y %H:%M", localtime(&tt));
    return buf;
}

static string fmtCoverage(const Product &p) {
    double c = p.coverage();
    if (c < 0) return "N/A";
    ostringstream o;
    o << fixed << setprecision(1) << c << " days";
    return o.str();
}

static void line(int n = 78) { cout << string(n, '-') << "\n"; }

// ---------- screens ----------
static void printAlerts(const Inventory &inv) {
    bool any = false;
    for (const auto &p : inv.products) {
        if (p.isLow()) {
            any = true;
            cout << "  [!] " << p.name << " has only " << p.stock
                 << " units left (alert level: " << p.threshold
                 << "). Consider restocking.\n";
        }
    }
    if (!any) cout << "  No low-stock alerts. All products are above their alert levels.\n";
}

static void dashboard(const Inventory &inv) {
    int units = 0, sold = 0, low = 0;
    for (const auto &p : inv.products) {
        units += p.stock;
        sold += p.totalSold();
        if (p.isLow()) low++;
    }
    cout << "\n=== DASHBOARD ===\n";
    cout << "Total products      : " << inv.products.size() << "\n";
    cout << "Total units in stock: " << units << "\n";
    cout << "Units sold          : " << sold << "\n";
    cout << "Low-stock items     : " << low << "\n\n";
    cout << "Low-stock alerts:\n";
    printAlerts(inv);
    cout << "\nInventory snapshot:\n";
    line();
    cout << left << setw(22) << "Product" << setw(8) << "Stock" << setw(12)
         << "Avg/day" << setw(16) << "Coverage" << "Status\n";
    line();
    for (const auto &p : inv.products) {
        cout << left << setw(22) << p.name.substr(0, 21) << setw(8) << p.stock
             << setw(12) << fixed << setprecision(1) << p.avgDaily()
             << setw(16) << fmtCoverage(p) << (p.isLow() ? "LOW STOCK" : "In stock")
             << "\n";
    }
    line();
}

static void listProducts(const vector<const Product *> &list) {
    if (list.empty()) {
        cout << "  No matching products.\n";
        return;
    }
    line();
    cout << left << setw(5) << "ID" << setw(22) << "Product" << setw(8)
         << "Stock" << setw(12) << "Price" << setw(10) << "Alert@"
         << "Status\n";
    line();
    for (auto p : list) {
        cout << left << setw(5) << p->id << setw(22) << p->name.substr(0, 21)
             << setw(8) << p->stock << "Rs." << setw(8) << fixed
             << setprecision(2) << p->price << setw(10) << p->threshold
             << (p->isLow() ? "LOW STOCK" : "In stock") << "\n";
    }
    line();
}

static void addProduct(Inventory &inv) {
    cout << "\n=== ADD A PRODUCT ===\n";
    string name = trim(readLine("Product name: "));
    if (name.empty() || name.find('|') != string::npos) {
        cout << "  Name cannot be empty or contain '|'.\n";
        return;
    }
    if (inv.exists(name)) {
        cout << "  This product already exists.\n";
        return;
    }
    int stock, thr;
    double price;
    if (!readInt("Opening stock (units): ", 0, 1000000, stock)) return;
    if (!readInt("Low-stock level: ", 0, 1000000, thr)) return;
    if (!readDouble("Price per unit (Rs.): ", price)) return;
    inv.products.push_back({inv.nextId(), name, stock, thr, price, {}});
    inv.save();
    cout << "  Product added.\n";
}

static void searchProducts(const Inventory &inv) {
    cout << "\n=== SEARCH INVENTORY ===\n";
    string q = Inventory::lower(trim(readLine("Search by product name (blank = all): ")));
    vector<const Product *> res;
    for (const auto &p : inv.products)
        if (Inventory::lower(p.name).find(q) != string::npos) res.push_back(&p);
    listProducts(res);
}

static void updateProduct(Inventory &inv) {
    cout << "\n=== RESTOCK / UPDATE PRODUCT ===\n";
    vector<const Product *> all;
    for (const auto &p : inv.products) all.push_back(&p);
    listProducts(all);
    int id;
    if (!readInt("Product ID: ", 1, 1 << 30, id)) return;
    Product *p = inv.findById(id);
    if (!p) {
        cout << "  Product not found.\n";
        return;
    }
    cout << "  1) Add stock (restock)\n  2) Change low-stock level\n  3) Change price\n";
    int c;
    if (!readInt("Choose: ", 1, 3, c)) return;
    if (c == 1) {
        int q;
        if (!readInt("Units to add: ", 1, 1000000, q)) return;
        p->stock += q;
    } else if (c == 2) {
        int t;
        if (!readInt("New low-stock level: ", 0, 1000000, t)) return;
        p->threshold = t;
    } else {
        double pr;
        if (!readDouble("New price (Rs.): ", pr)) return;
        p->price = pr;
    }
    inv.save();
    cout << "  Updated.\n";
}

static void recordSale(Inventory &inv) {
    cout << "\n=== RECORD A SALE ===\n";
    if (inv.products.empty()) {
        cout << "  Add a product first.\n";
        return;
    }
    vector<const Product *> all;
    for (const auto &p : inv.products) all.push_back(&p);
    listProducts(all);
    int id, qty;
    if (!readInt("Product ID: ", 1, 1 << 30, id)) return;
    Product *p = inv.findById(id);
    if (!p) {
        cout << "  Product not found.\n";
        return;
    }
    if (!readInt("Quantity sold: ", 1, 1000000, qty)) return;
    if (qty > p->stock) {
        cout << "  Enter a quantity between 1 and the available stock (" << p->stock << ").\n";
        return;
    }
    p->stock -= qty;
    p->sales.push_back({qty, qty * p->price, Product::nowSec()});
    inv.save();
    cout << "  Sale recorded and stock updated. Amount: Rs." << fixed
         << setprecision(2) << qty * p->price << "\n";
    if (p->isLow())
        cout << "  [!] " << p->name << " is now at/below its alert level (" << p->stock << " left).\n";
}

static void recentSales(const Inventory &inv) {
    struct Row { string name; Sale s; };
    vector<Row> rows;
    for (const auto &p : inv.products)
        for (const auto &s : p.sales) rows.push_back({p.name, s});
    sort(rows.begin(), rows.end(),
         [](const Row &a, const Row &b) { return a.s.time > b.s.time; });
    cout << "\n=== RECENT SALES ===\n";
    if (rows.empty()) {
        cout << "  No sales recorded yet.\n";
        return;
    }
    line();
    cout << left << setw(18) << "Date" << setw(22) << "Product" << setw(10)
         << "Qty" << "Amount\n";
    line();
    int shown = 0;
    for (const auto &r : rows) {
        if (shown++ >= 20) break;
        cout << left << setw(18) << fmtTime(r.s.time) << setw(22)
             << r.name.substr(0, 21) << setw(10) << r.s.qty << "Rs." << fixed
             << setprecision(2) << r.s.amount << "\n";
    }
    line();
}

static void reports(const Inventory &inv) {
    cout << "\n=== STOCK COVERAGE REPORT ===\n";
    cout << "Estimated coverage = Current stock / Average daily sales\n";
    line();
    cout << left << setw(22) << "Product" << setw(10) << "Stock" << setw(12)
         << "Total sold" << setw(12) << "Avg/day" << "Coverage\n";
    line();
    for (const auto &p : inv.products) {
        cout << left << setw(22) << p.name.substr(0, 21) << setw(10) << p.stock
             << setw(12) << p.totalSold() << setw(12) << fixed
             << setprecision(2) << p.avgDaily() << fmtCoverage(p) << "\n";
    }
    line();
    cout << "Example: 100 packets in stock, 10 sold per day -> 100 / 10 = 10 days.\n"
            "Assumes the sales rate stays constant. With no sales, coverage is N/A.\n";
    cout << "\nAlerts:\n";
    printAlerts(inv);
}

int main() {
    Inventory inv;
    cout << "==============================================\n"
            "  SmartStock - Inventory Prediction for Shops\n"
            "==============================================\n";
    while (true) {
        cout << "\nMAIN MENU\n"
                "  1. Dashboard\n"
                "  2. List / search products\n"
                "  3. Add product\n"
                "  4. Restock / update product\n"
                "  5. Record sale\n"
                "  6. Recent sales\n"
                "  7. Reports & alerts\n"
                "  8. Reset demo data\n"
                "  0. Exit\n";
        int c;
        if (!readInt("Choose an option: ", 0, 8, c)) continue;
        switch (c) {
            case 1: dashboard(inv); break;
            case 2: searchProducts(inv); break;
            case 3: addProduct(inv); break;
            case 4: updateProduct(inv); break;
            case 5: recordSale(inv); break;
            case 6: recentSales(inv); break;
            case 7: reports(inv); break;
            case 8: {
                string a = Inventory::lower(trim(readLine("Reset all products and sales to sample data? (y/n): ")));
                if (a == "y" || a == "yes") {
                    inv.resetDemo();
                    cout << "  Demo data restored.\n";
                }
                break;
            }
            case 0:
                inv.save();
                cout << "Goodbye!\n";
                return 0;
        }
    }
}
