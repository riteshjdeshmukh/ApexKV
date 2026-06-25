#include <iostream>
#include <fstream>
#include <string>

// ============================================================================
// 1. DATA STRUCTURES: DOUBLY LINKED LIST & AVL TREE
// ============================================================================

struct CacheNode {
    std::string key;
    std::string value;
    CacheNode* prev;
    CacheNode* next;
    CacheNode(std::string k, std::string v) : key(k), value(v), prev(nullptr), next(nullptr) {}
};

struct AVLNode {
    std::string key;
    CacheNode* cacheRef; // Direct pointer to the LRU Cache node for O(1) transitions
    AVLNode* left;
    AVLNode* right;
    int height;
    
    AVLNode(std::string k, CacheNode* ref) 
        : key(k), cacheRef(ref), left(nullptr), right(nullptr), height(1) {}
};

// ============================================================================
// 2. STORAGE ENGINE: AVL TREE MANAGEMENT
// ============================================================================
class AVLEngine {
private:
    int getHeight(AVLNode* node) { return node ? node->height : 0; }
    
    int getBalance(AVLNode* node) { 
        return node ? getHeight(node->left) - getHeight(node->right) : 0; 
    }
    
    int max(int a, int b) { return (a > b) ? a : b; }

    AVLNode* rightRotate(AVLNode* y) {
        AVLNode* x = y->left;
        AVLNode* T2 = x->right;
        x->right = y;
        y->left = T2;
        y->height = max(getHeight(y->left), getHeight(y->right)) + 1;
        x->height = max(getHeight(x->left), getHeight(x->right)) + 1;
        return x;
    }

    AVLNode* leftRotate(AVLNode* x) {
        AVLNode* y = x->right;
        AVLNode* T2 = y->left;
        y->left = x;
        x->right = T2;
        x->height = max(getHeight(x->left), getHeight(x->right)) + 1;
        y->height = max(getHeight(y->left), getHeight(y->right)) + 1;
        return y;
    }

public:
    AVLNode* root = nullptr;

    AVLNode* insert(AVLNode* node, std::string key, CacheNode* ref) {
        if (!node) return new AVLNode(key, ref);

        if (key < node->key)
            node->left = insert(node->left, key, ref);
        else if (key > node->key)
            node->right = insert(node->right, key, ref);
        else {
            node->cacheRef = ref; // Update reference if key duplicate
            return node;
        }

        node->height = 1 + max(getHeight(node->left), getHeight(node->right));
        int balance = getBalance(node);

        // Left Left Case
        if (balance > 1 && key < node->left->key) return rightRotate(node);
        // Right Right Case
        if (balance < -1 && key > node->right->key) return leftRotate(node);
        // Left Right Case
        if (balance > 1 && key > node->left->key) {
            node->left = leftRotate(node->left);
            return rightRotate(node);
        }
        // Right Left Case
        if (balance < -1 && key < node->right->key) {
            node->right = rightRotate(node->right);
            return leftRotate(node);
        }
        return node;
    }

    AVLNode* minValueNode(AVLNode* node) {
        AVLNode* current = node;
        while (current && current->left != nullptr) current = current->left;
        return current;
    }

    AVLNode* remove(AVLNode* node, std::string key) {
        if (!node) return node;

        if (key < node->key)
            node->left = remove(node->left, key);
        else if (key > node->key)
            node->right = remove(node->right, key);
        else {
            if (!node->left || !node->right) {
                AVLNode* temp = node->left ? node->left : node->right;
                if (!temp) {
                    temp = node;
                    node = nullptr;
                } else *node = *temp;
                delete temp;
            } else {
                AVLNode* temp = minValueNode(node->right);
                node->key = temp->key;
                node->cacheRef = temp->cacheRef;
                node->right = remove(node->right, temp->key);
            }
        }

        if (!node) return node;

        node->height = 1 + max(getHeight(node->left), getHeight(node->right));
        int balance = getBalance(node);

        if (balance > 1 && getBalance(node->left) >= 0) return rightRotate(node);
        if (balance > 1 && getBalance(node->left) < 0) {
            node->left = leftRotate(node->left);
            return rightRotate(node);
        }
        if (balance < -1 && getBalance(node->right) <= 0) return leftRotate(node);
        if (balance < -1 && getBalance(node->right) > 0) {
            node->right = rightRotate(node->right);
            return leftRotate(node);
        }
        return node;
    }

    AVLNode* search(AVLNode* node, std::string key) {
        if (!node || node->key == key) return node;
        if (node->key < key) return search(node->right, key);
        return search(node->left, key);
    }
    
    void clear(AVLNode* node) {
        if (!node) return;
        clear(node->left);
        clear(node->right);
        delete node;
    }
};

// ============================================================================
// 3. THE KEY-VALUE STORE (LRU + PERSISTENCE INTEGRATION)
// ============================================================================
class KVStore {
private:
    AVLEngine index;
    CacheNode* head;
    CacheNode* tail;
    size_t capacity;
    size_t size;
    std::string walFilename;
    std::ofstream walOut;

    void detachNode(CacheNode* node) {
        if (node->prev) node->prev->next = node->next;
        else head = node->next;
        
        if (node->next) node->next->prev = node->prev;
        else tail = node->prev;
    }

    void moveToHead(CacheNode* node) {
        detachNode(node);
        node->next = head;
        node->prev = nullptr;
        if (head) head->prev = node;
        head = node;
        if (!tail) tail = head;
    }

    void logMutation(const std::string& cmd, const std::string& key, const std::string& value = "") {
        if (walOut.is_open()) {
            walOut << cmd << " " << key << (value.empty() ? "" : " " + value) << "\n";
            walOut.flush(); // Guarantee persistence onto disk platter/SSD block
        }
    }

public:
    KVStore(size_t cap, std::string logFile) 
        : head(nullptr), tail(nullptr), capacity(cap), size(0), walFilename(logFile) {
        
        // Replay WAL log if it exists to recover state
        recoverFromWAL();
        
        // Open WAL stream in append mode for live traffic
        walOut.open(walFilename, std::ios::app);
    }

    ~KVStore() {
        if (walOut.is_open()) walOut.close();
        index.clear(index.root);
        CacheNode* curr = head;
        while (curr) {
            CacheNode* next = curr->next;
            delete curr;
            curr = next;
        }
    }

    std::string get(std::string key) {
        AVLNode* res = index.search(index.root, key);
        if (!res) return "ERR: Key Not Found";

        // Cache hit: Move to head of LRU List
        moveToHead(res->cacheRef);
        return res->cacheRef->value;
    }

    void set(std::string key, std::string value, bool triggerLog = true) {
        AVLNode* res = index.search(index.root, key);

        if (res) {
            // Key exists: update value and bring to head
            res->cacheRef->value = value;
            moveToHead(res->cacheRef);
        } else {
            // New entry
            if (size >= capacity) {
                // Evict oldest node (tail)
                CacheNode* oldTail = tail;
                if (oldTail) {
                    index.root = index.remove(index.root, oldTail->key);
                    detachNode(oldTail);
                    delete oldTail;
                    size--;
                }
            }
            
            CacheNode* newNode = new CacheNode(key, value);
            // Insert at front of list
            if (!head) {
                head = tail = newNode;
            } else {
                newNode->next = head;
                head->prev = newNode;
                head = newNode;
            }
            
            index.root = index.insert(index.root, key, newNode);
            size++;
        }

        if (triggerLog) {
            logMutation("SET", key, value);
        }
    }

    void del(std::string key, bool triggerLog = true) {
        AVLNode* res = index.search(index.root, key);
        if (!res) return;

        CacheNode* targetNode = res->cacheRef;
        index.root = index.remove(index.root, key);
        detachNode(targetNode);
        delete targetNode;
        size--;

        if (triggerLog) {
            logMutation("DEL", key);
        }
    }

    void recoverFromWAL() {
        std::ifstream walIn(walFilename);
        if (!walIn.is_open()) return;

        std::string cmd, key, value;
        while (walIn >> cmd >> key) {
            if (cmd == "SET") {
                walIn >> value;
                set(key, value, false); // false prevents write amplification loops
            } else if (cmd == "DEL") {
                del(key, false);
            }
        }
        walIn.close();
    }
};

// ============================================================================
// 4. VERIFICATION RUNNER
// ============================================================================
int main() {
    std::cout << "=== Initializing KV Store (Capacity: 3) ===" << std::endl;
    {
        KVStore store(3, "engine.wal");

        store.set("user_1", "Alice");
        store.set("user_2", "Bob");
        store.set("user_3", "Charlie");

        std::cout << "Fetch user_1: " << store.get("user_1") << " (Should be Alice)\n";
        
        // This set operation forces an LRU eviction because capacity is capped at 3.
        // Since user_1 was just read, user_2 is the least recently used element and gets booted.
        store.set("user_4", "David");

        std::cout << "Fetch user_2: " << store.get("user_2") << " (Should be ERR: Key Not Found)\n";
        std::cout << "Fetch user_4: " << store.get("user_4") << " (Should be David)\n";
    } 
    // The instance above goes out of scope and is destroyed.

    std::cout << "\n=== Simulating Crash Recovery / System Restart ===" << std::endl;
    {
        // Re-instantiating reads from the raw 'engine.wal' file automatically
        KVStore recoveredStore(3, "engine.wal");
        std::cout << "Recovered user_1: " << recoveredStore.get("user_1") << " (Should preserve Alice)\n";
        std::cout << "Recovered user_4: " << recoveredStore.get("user_4") << " (Should preserve David)\n";
    }

    return 0;
}