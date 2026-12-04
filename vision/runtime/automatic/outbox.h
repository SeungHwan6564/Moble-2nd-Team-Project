#pragma once
#include "submission.h"
#include <memory>
class Outbox {
public:
    explicit Outbox(std::filesystem::path root);
    ~Outbox();
    std::filesystem::path store(const FrozenSubmission&);
    FrozenSubmission load(const std::filesystem::path&) const;
    std::vector<std::filesystem::path> list(const std::string& state) const;
    std::filesystem::path mark(const std::filesystem::path&,const std::string& state);
    void saveReceipt(const std::filesystem::path&,const std::string& response);
    void localReview(const CycleResult&,const std::string& reason);
private:
    struct Lock;
    std::unique_ptr<Lock> lock_;
    std::filesystem::path root_;
};
