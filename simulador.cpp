// simulador.cpp
// Simulador de substituição de páginas: FIFO, LRU e Ótimo (Belady)
// Compilar: g++ -std=c++17 -O2 -Wall -o simulador simulador.cpp
// Uso:      ./simulador <num_quadros> <arquivo_referencias> [-v]
//
// Conceitos de SO mapeados no código:
//  - "quadro" (frame)      -> posição física na RAM
//  - "referência"          -> página solicitada pela CPU
//  - page fault            -> página não está em nenhum quadro
//  - fila FIFO             -> ordem de chegada das páginas
//  - LRU                   -> timestamp do último uso de cada página
//  - Ótimo                 -> olha o futuro da sequência (oráculo)

#include <iostream>
#include <fstream>
#include <vector>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <limits>
#include <string>
#include <algorithm>

using namespace std;

// ---------- Resultado de uma simulação ----------
struct Resultado {
    string algoritmo;
    int quadros;
    int faults = 0;
    int hits = 0;
    int total = 0;
    double taxaAcerto() const {
        return total ? 100.0 * hits / total : 0.0;
    }
};

// ---------- FIFO ----------
// Fila de quadros na ordem em que as páginas entraram.
// Quando precisa substituir, sai a mais antiga (front).
Resultado simularFIFO(const vector<int>& refs, int numQuadros, bool verbose) {
    Resultado r{"FIFO", numQuadros, 0, 0, (int)refs.size()};
    queue<int> fila;                 // ordem de chegada
    unordered_set<int> naMemoria;    // páginas presentes

    for (size_t i = 0; i < refs.size(); ++i) {
        int p = refs[i];
        if (naMemoria.count(p)) {
            r.hits++;
            if (verbose) cout << "  [FIFO] ref " << p << " -> HIT\n";
            continue;
        }
        r.faults++;
        if ((int)naMemoria.size() == numQuadros) {
            int vitima = fila.front(); fila.pop();
            naMemoria.erase(vitima);
            if (verbose) cout << "  [FIFO] ref " << p << " -> FAULT, substitui " << vitima << "\n";
        } else if (verbose) {
            cout << "  [FIFO] ref " << p << " -> FAULT, quadro livre\n";
        }
        fila.push(p);
        naMemoria.insert(p);
    }
    return r;
}

// ---------- LRU ----------
// Mantém o "tempo do último uso" de cada página presente.
// Quando precisa substituir, sai a que tem o menor timestamp.
Resultado simularLRU(const vector<int>& refs, int numQuadros, bool verbose) {
    Resultado r{"LRU", numQuadros, 0, 0, (int)refs.size()};
    unordered_map<int, int> ultimoUso; // página -> instante do último uso

    for (size_t i = 0; i < refs.size(); ++i) {
        int p = refs[i];
        auto it = ultimoUso.find(p);
        if (it != ultimoUso.end()) {
            r.hits++;
            it->second = (int)i;
            if (verbose) cout << "  [LRU] ref " << p << " -> HIT\n";
            continue;
        }
        r.faults++;
        if ((int)ultimoUso.size() == numQuadros) {
            // procura a página com menor ultimoUso (a mais antiga em uso)
            int vitima = -1, menor = numeric_limits<int>::max();
            for (auto& kv : ultimoUso) {
                if (kv.second < menor) { menor = kv.second; vitima = kv.first; }
            }
            ultimoUso.erase(vitima);
            if (verbose) cout << "  [LRU] ref " << p << " -> FAULT, substitui " << vitima << "\n";
        } else if (verbose) {
            cout << "  [LRU] ref " << p << " -> FAULT, quadro livre\n";
        }
        ultimoUso[p] = (int)i;
    }
    return r;
}

// ---------- Ótimo (Belady) ----------
// Quando precisa substituir, escolhe a página cujo próximo uso está
// mais distante no futuro (ou que nunca mais será usada).
// É "oráculo": só serve como limite teórico, não é implementável no SO real.
Resultado simularOtimo(const vector<int>& refs, int numQuadros, bool verbose) {
    Resultado r{"Otimo", numQuadros, 0, 0, (int)refs.size()};
    unordered_set<int> naMemoria;

    for (size_t i = 0; i < refs.size(); ++i) {
        int p = refs[i];
        if (naMemoria.count(p)) {
            r.hits++;
            if (verbose) cout << "  [OTIMO] ref " << p << " -> HIT\n";
            continue;
        }
        r.faults++;
        if ((int)naMemoria.size() == numQuadros) {
            int vitima = -1, maisDistante = -1;
            for (int q : naMemoria) {
                // procura próxima ocorrência de q a partir de i+1
                int prox = numeric_limits<int>::max();
                for (size_t j = i + 1; j < refs.size(); ++j) {
                    if (refs[j] == q) { prox = (int)j; break; }
                }
                if (prox > maisDistante) { maisDistante = prox; vitima = q; }
            }
            naMemoria.erase(vitima);
            if (verbose) cout << "  [OTIMO] ref " << p << " -> FAULT, substitui " << vitima << "\n";
        } else if (verbose) {
            cout << "  [OTIMO] ref " << p << " -> FAULT, quadro livre\n";
        }
        naMemoria.insert(p);
    }
    return r;
}

// ---------- utilitários ----------
vector<int> lerReferencias(const string& caminho) {
    ifstream f(caminho);
    if (!f) { cerr << "Erro: nao abri " << caminho << "\n"; exit(1); }
    vector<int> v; int x;
    while (f >> x) v.push_back(x);
    return v;
}

void imprimir(const Resultado& r) {
    cout << "Algoritmo: " << r.algoritmo
         << " | Quadros: " << r.quadros
         << " | Total refs: " << r.total
         << " | Page faults: " << r.faults
         << " | Hits: " << r.hits
         << " | Taxa de acerto: " << r.taxaAcerto() << "%\n";
}

int main(int argc, char** argv) {
    if (argc < 3) {
        cerr << "Uso: " << argv[0] << " <num_quadros> <arquivo_referencias> [-v]\n";
        return 1;
    }
    int quadros = stoi(argv[1]);
    string arq = argv[2];
    bool verbose = (argc >= 4 && string(argv[3]) == "-v");

    vector<int> refs = lerReferencias(arq);
    cout << "Sequencia de referencias (" << refs.size() << "): ";
    for (int p : refs) cout << p << " ";
    cout << "\n\n";

    Resultado f = simularFIFO (refs, quadros, verbose);
    Resultado l = simularLRU  (refs, quadros, verbose);
    Resultado o = simularOtimo(refs, quadros, verbose);

    cout << "\n=== RESULTADOS ===\n";
    imprimir(f); imprimir(l); imprimir(o);
    return 0;
}