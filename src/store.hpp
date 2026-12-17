#pragma once

#include <optional>
#include <string>
#include <unordered_map>

class Store {
public:
    const std::string* get(const std::string& key) const;
    bool set(const std::string& key, const std::string& value);
    bool del(const std::string& key);
    std::size_t size() const { return data.size(); }
    Store snapshot() const { return *this; }
    void replaceBySwap(Store& other) { data.swap(other.data); }

private:
    std::unordered_map<std::string, std::string> data;
};

class Transaction {
public:
    bool begin(const Store& store);
    bool commit(Store& store);
    bool rollback();
    void discard() { working.reset(); }
    Store& view(Store& store) { return working ? *working : store; }

private:
    std::optional<Store> working;
};
