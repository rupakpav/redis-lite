#include "store.hpp"

const std::string* Store::get(const std::string& key) const {
    const auto it = data.find(key);
    return it == data.end() ? nullptr : &it->second;
}

bool Store::set(const std::string& key, const std::string& value) {
    if (data.size() == 1000 && data.find(key) == data.end()) {
        return false;
    }
    data.insert_or_assign(key, value);
    return true;
}

bool Store::del(const std::string& key) {
    return data.erase(key) != 0;
}

bool Transaction::begin(const Store& store) {
    if (working) {
        return false;
    }
    working = store.snapshot();
    return true;
}

bool Transaction::commit(Store& store) {
    if (!working) {
        return false;
    }
    store.replaceBySwap(*working);
    discard();
    return true;
}

bool Transaction::rollback(){
    if (!working){
        return false;
    }
    discard();
    return true;
}
