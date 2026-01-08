#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <sstream>

using namespace std;

// структура перехода автомата
struct Transition {
    string from;
    string symbol;
    string to;
};

// храним регулярку как строку
struct Regex {
    string expr;

    Regex() {
        expr = "empty";
    }

    Regex(string s) {
        expr = s;
    }

    bool isEmpty() {
        return expr == "empty" || expr == "";
    }

    bool isEpsilon() {
        return expr == "eps";
    }
};

// проверяем нужны ли скобки
bool needsBrackets(string s) {
    if (s.find(';') != string::npos) return true;
    if (s.find(',') != string::npos) return true;
    if (s.find('#') != string::npos) return true;
    return false;
}

// объединение двух регулярок (операция ;)
Regex regexUnion(Regex a, Regex b) {
    if (a.isEmpty()) return b;
    if (b.isEmpty()) return a;
    if (a.expr == b.expr) return a;

    if (a.isEpsilon()) {
        Regex result;
        result.expr = "[" + b.expr + "]";
        return result;
    }
    if (b.isEpsilon()) {
        Regex result;
        result.expr = "[" + a.expr + "]";
        return result;
    }

    string left = a.expr;
    string right = b.expr;

    if (needsBrackets(left)) left = "(" + left + ")";
    if (needsBrackets(right)) right = "(" + right + ")";

    Regex result;
    result.expr = left + ";" + right;
    return result;
}

// конкатенация (операция ,)
Regex regexConcat(Regex a, Regex b) {
    if (a.isEmpty() || b.isEmpty()) {
        Regex result;
        result.expr = "empty";
        return result;
    }

    if (a.isEpsilon()) return b;
    if (b.isEpsilon()) return a;

    string left = a.expr;
    string right = b.expr;

    if (needsBrackets(left)) left = "(" + left + ")";
    if (needsBrackets(right)) right = "(" + right + ")";

    Regex result;
    result.expr = left + "," + right;
    return result;
}

// звездочка Клини (итерация)
Regex regexStar(Regex a) {
    if (a.isEmpty() || a.isEpsilon()) {
        Regex result;
        result.expr = "eps";
        return result;
    }

    string s = a.expr;
    if (needsBrackets(s)) s = "(" + s + ")";

    Regex result;
    result.expr = s + "#";
    return result;
}

// глобальные переменные
set<string> states;
set<string> alphabet;
string startState;
set<string> finalStates;
vector<Transition> transitions;
map<pair<string, string>, Regex> matrix;

// убираем пробелы
string trim(string s) {
    int start = 0;
    int end = s.length();

    while (start < end && (s[start] == ' ' || s[start] == '\t')) {
        start++;
    }
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t')) {
        end--;
    }

    return s.substr(start, end - start);
}

// разбиваем строку по запятым
vector<string> splitByComma(string s) {
    vector<string> result;
    stringstream ss(s);
    string item;

    while (getline(ss, item, ',')) {
        item = trim(item);
        if (item != "") {
            result.push_back(item);
        }
    }

    return result;
}

// загрузка автомата из файла
bool loadAutomaton(string filename) {
    ifstream file(filename);

    if (!file.is_open()) {
        setlocale(LC_ALL, "Russian"); 
        cout << "Ошибка: не могу открыть файл " << filename << endl;
        return false;
    }

    string line;
    bool readingTransitions = false;

    while (getline(file, line)) {
        if (line.empty()) continue;
        if (line[0] == '#') continue;

        line = trim(line);
        if (line.empty()) continue;

        if (line.find("states:") == 0) {
            readingTransitions = false;
            vector<string> parts = splitByComma(line.substr(7));
            for (int i = 0; i < parts.size(); i++) {
                states.insert(parts[i]);
            }
        }
        else if (line.find("start:") == 0) {
            readingTransitions = false;
            startState = trim(line.substr(6));
        }
        else if (line.find("final:") == 0) {
            readingTransitions = false;
            vector<string> parts = splitByComma(line.substr(6));
            for (int i = 0; i < parts.size(); i++) {
                finalStates.insert(parts[i]);
            }
        }
        else if (line.find("alphabet:") == 0) {
            readingTransitions = false;
            vector<string> parts = splitByComma(line.substr(9));
            for (int i = 0; i < parts.size(); i++) {
                alphabet.insert(parts[i]);
            }
        }
        else if (line.find("transitions:") == 0) {
            readingTransitions = true;
        }
        else if (readingTransitions) {
            vector<string> parts = splitByComma(line);
            if (parts.size() >= 3) {
                Transition t;
                t.from = parts[0];
                t.symbol = parts[1];
                t.to = parts[2];
                transitions.push_back(t);
            }
        }
    }

    file.close();
    return true;
}

// инициализация матрицы переходов
void initMatrix() {
    for (set<string>::iterator it1 = states.begin(); it1 != states.end(); it1++) {
        for (set<string>::iterator it2 = states.begin(); it2 != states.end(); it2++) {
            matrix[make_pair(*it1, *it2)] = Regex();
        }
    }

    for (int i = 0; i < transitions.size(); i++) {
        Transition t = transitions[i];
        pair<string, string> key = make_pair(t.from, t.to);

        Regex current = matrix[key];
        Regex symbol;
        symbol.expr = t.symbol;

        matrix[key] = regexUnion(current, symbol);
    }

    if (startState != "") {
        pair<string, string> key = make_pair(startState, startState);
        Regex eps;
        eps.expr = "eps";
        matrix[key] = regexUnion(matrix[key], eps);
    }

    for (set<string>::iterator it = finalStates.begin(); it != finalStates.end(); it++) {
        pair<string, string> key = make_pair(*it, *it);
        Regex eps;
        eps.expr = "eps";
        matrix[key] = regexUnion(matrix[key], eps);
    }
}

// удаление состояния
void eliminateState(string state, vector<string>& stateList) {
    vector<string> incoming;
    vector<string> outgoing;

    for (int i = 0; i < stateList.size(); i++) {
        string other = stateList[i];
        if (other == state) continue;

        pair<string, string> keyIn = make_pair(other, state);
        pair<string, string> keyOut = make_pair(state, other);

        if (!matrix[keyIn].isEmpty()) {
            incoming.push_back(other);
        }
        if (!matrix[keyOut].isEmpty()) {
            outgoing.push_back(other);
        }
    }

    pair<string, string> loopKey = make_pair(state, state);
    Regex loop = matrix[loopKey];
    Regex starLoop = regexStar(loop);

    for (int i = 0; i < incoming.size(); i++) {
        for (int j = 0; j < outgoing.size(); j++) {
            string in = incoming[i];
            string out = outgoing[j];

            if (in == state && out == state) continue;

            pair<string, string> keyIn = make_pair(in, state);
            pair<string, string> keyOut = make_pair(state, out);
            pair<string, string> keyDirect = make_pair(in, out);

            Regex pathIn = matrix[keyIn];
            Regex pathOut = matrix[keyOut];

            if (pathIn.isEmpty() || pathOut.isEmpty()) continue;

            Regex newPath = regexConcat(pathIn, starLoop);
            newPath = regexConcat(newPath, pathOut);

            Regex oldPath = matrix[keyDirect];
            matrix[keyDirect] = regexUnion(oldPath, newPath);
        }
    }

    for (int i = 0; i < stateList.size(); i++) {
        string other = stateList[i];
        matrix.erase(make_pair(state, other));
        matrix.erase(make_pair(other, state));
    }
    matrix.erase(make_pair(state, state));
}

// преобразование в регулярку
string convertToRegex() {
    if (states.empty()) {
        return "empty";
    }

    cout << endl << "Начинаю преобразование..." << endl;

    vector<string> stateList;
    for (set<string>::iterator it = states.begin(); it != states.end(); it++) {
        stateList.push_back(*it);
    }

    for (int i = 0; i < stateList.size(); i++) {
        string state = stateList[i];

        if (state == startState) continue;
        if (finalStates.find(state) != finalStates.end()) continue;

        cout << "Удаляю состояние: " << state << endl;
        eliminateState(state, stateList);
    }

    Regex result;

    for (set<string>::iterator it = finalStates.begin(); it != finalStates.end(); it++) {
        string finalState = *it;

        pair<string, string> pathKey = make_pair(startState, finalState);
        Regex path = matrix[pathKey];

        pair<string, string> loopKey = make_pair(finalState, finalState);
        Regex loop = matrix[loopKey];
        Regex starLoop = regexStar(loop);

        Regex fullPath = regexConcat(path, starLoop);

        result = regexUnion(result, fullPath);
    }

    if (result.expr.empty() || result.expr == "empty") {
        return "empty";
    }

    return result.expr;
}

// вывод информации
void printAutomaton() {
    setlocale(LC_ALL, "Russian");
    cout << endl << "=== ИНФОРМАЦИЯ ОБ АВТОМАТЕ ===" << endl;

    cout << "Состояния: ";
    for (set<string>::iterator it = states.begin(); it != states.end(); it++) {
        cout << *it << " ";
    }
    cout << endl;

    cout << "Алфавит: ";
    for (set<string>::iterator it = alphabet.begin(); it != alphabet.end(); it++) {
        cout << *it << " ";
    }
    cout << endl;

    cout << "Начальное: " << startState << endl;

    cout << "Конечные: ";
    for (set<string>::iterator it = finalStates.begin(); it != finalStates.end(); it++) {
        cout << *it << " ";
    }
    cout << endl;

    cout << "Переходы:" << endl;
    for (int i = 0; i < transitions.size(); i++) {
        cout << "  " << transitions[i].from << " --" << transitions[i].symbol;
        cout << "--> " << transitions[i].to << endl;
    }
    cout << "===============================" << endl;
}

int main(int argc, char* argv[]) {
    setlocale(LC_ALL, "Russian");
    cout << "================================" << endl;
    cout << "Преобразование КА в рег. выражение" << endl;
    cout << "Алгоритм удаления состояний" << endl;
    cout << "================================" << endl;

    // проверяем что файл указан
    string filename;
    if (argc > 1) {
        filename = argv[1];
    }

    else {
        setlocale(LC_ALL, "Russian");
        cout << "Использование: automaton.exe <файл.txt>" << endl;
        cout << "Пример: automaton.exe test.txt" << endl;
        return 1;
    }

    // загружаем автомат
    if (!loadAutomaton(filename)) {
        cout << "Не удалось загрузить автомат из файла " << filename << endl;
        return 1;
    }
    setlocale(LC_ALL, "Russian");
    cout << "Автомат загружен из " << filename << endl;

    initMatrix();
    printAutomaton();

    string regex = convertToRegex();

    cout << endl << "=== РЕЗУЛЬТАТ ===" << endl;
    cout << "Регулярное выражение: " << regex << endl;
    cout << "==================" << endl;

    // сохраняем результат
    ofstream resultFile("result.txt");
    resultFile << "Файл: " << filename << endl;
    resultFile << "Результат: " << regex << endl;
    resultFile.close();

    cout << "Сохранено в result.txt" << endl;

    return 0;
}