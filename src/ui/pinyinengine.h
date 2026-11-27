#pragma once

#include <QDir>
#include <QFileInfo>
#include <QLibrary>
#include <QStandardPaths>
#include <QStringList>
#include <QVector>

// Runtime adapter for the libpinyin 2.8 C API. The library and its dictionary
// remain system dependencies; no engine source or dictionary is copied here.
// API: https://github.com/libpinyin/libpinyin/blob/2.8.1/src/pinyin.h
class PinyinEngine {
public:
    struct Candidate { unsigned int index; QString text; };
    struct Choice { QString text; int consumed = 0; };

    bool initialize()
    {
        if (instance_) return true;
        library_.setFileNameAndVersion("pinyin", 15);
        if (!library_.load()) return false;
        if (!resolve(init_, "pinyin_init") || !resolve(alloc_, "pinyin_alloc_instance")
            || !resolve(free_, "pinyin_free_instance") || !resolve(fini_, "pinyin_fini")
            || !resolve(reset_, "pinyin_reset") || !resolve(parse_, "pinyin_parse_more_full_pinyins")
            || !resolve(guess_, "pinyin_guess_sentence") || !resolve(candidates_, "pinyin_guess_candidates")
            || !resolve(count_, "pinyin_get_n_candidate") || !resolve(get_, "pinyin_get_candidate")
            || !resolve(text_, "pinyin_get_candidate_string") || !resolve(choose_, "pinyin_choose_candidate")
            || !resolve(type_, "pinyin_get_candidate_type")) return false;
        const QStringList paths = {
            qEnvironmentVariable("HELI_PINYIN_DATA"),
            "/usr/lib/aarch64-linux-gnu/libpinyin/data",
            "/usr/lib/x86_64-linux-gnu/libpinyin/data",
            "/usr/lib/libpinyin/data", "/usr/share/libpinyin/data"
        };
        const QString user = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/pinyin";
        if (!QDir().mkpath(user)) return false;
        for (const auto &path : paths) {
            if (path.isEmpty() || !QFileInfo::exists(path + "/table.conf")) continue;
            context_ = init_(path.toUtf8().constData(), user.toUtf8().constData());
            if (!context_) continue;
            instance_ = alloc_(context_);
            if (instance_) return true;
            fini_(context_);
            context_ = nullptr;
        }
        return false;
    }

    ~PinyinEngine()
    {
        if (instance_) free_(instance_);
        if (context_) fini_(context_);
    }

    QVector<Candidate> search(const QString &spelling)
    {
        QVector<Candidate> result;
        if (!instance_) return result;
        if (spelling.isEmpty()) { reset(); return result; }
        // Keep the decoder constraints after selecting one word from a phrase.
        // Sentence candidates include the already committed prefix; normal word
        // candidates do not. Re-parsing only the suffix would lose this context.
        if (!cursor_ || remaining_ != spelling) {
            reset();
            original_ = spelling;
            if (!parse_(instance_, spelling.toLatin1().constData())) return result;
        }
        if (!guess_(instance_)) return result;
        // Exclude longer completions; sort by phrase length and frequency.
        if (!candidates_(instance_, cursor_, 0x2 | 0x4 | 0x10)) return result;
        unsigned int count = 0;
        count_(instance_, &count);
        for (unsigned int i = 0; i < qMin(count, 128u); ++i) {
            void *candidate = nullptr;
            const char *word = nullptr;
            if (get_(instance_, i, &candidate) && text_(instance_, candidate, &word) && word) {
                QString value = QString::fromUtf8(word);
                int type = 0;
                if (type_(instance_, candidate, &type) && type == 1 && value.startsWith(committed_))
                    value.remove(0, committed_.size());
                if (!value.isEmpty()) result.append({i, value});
            }
        }
        return result;
    }

    Choice choose(const Candidate &candidate)
    {
        void *value = nullptr;
        if (!instance_ || !get_(instance_, candidate.index, &value)) return {};
        // libpinyin returns the consumed offset in the original ASCII spelling.
        const int cursor = choose_(instance_, cursor_, value);
        if (cursor <= cursor_ || cursor > original_.size()) return {};
        const int consumed = cursor - cursor_;
        cursor_ = cursor;
        committed_ += candidate.text;
        remaining_ = original_.mid(cursor_);
        return {candidate.text, consumed};
    }

    void reset()
    {
        if (instance_) reset_(instance_);
        cursor_ = 0;
        original_.clear();
        committed_.clear();
        remaining_.clear();
    }

private:
    template<typename T> bool resolve(T &function, const char *name)
    {
        function = reinterpret_cast<T>(library_.resolve(name));
        return function != nullptr;
    }
    QLibrary library_;
    void *context_ = nullptr, *instance_ = nullptr;
    int cursor_ = 0;
    QString original_, committed_, remaining_;
    void *(*init_)(const char *, const char *) = nullptr;
    void *(*alloc_)(void *) = nullptr;
    void (*free_)(void *) = nullptr;
    void (*fini_)(void *) = nullptr;
    bool (*reset_)(void *) = nullptr;
    size_t (*parse_)(void *, const char *) = nullptr;
    bool (*guess_)(void *) = nullptr;
    bool (*candidates_)(void *, size_t, unsigned int) = nullptr;
    bool (*count_)(void *, unsigned int *) = nullptr;
    bool (*get_)(void *, unsigned int, void **) = nullptr;
    bool (*text_)(void *, void *, const char **) = nullptr;
    bool (*type_)(void *, void *, int *) = nullptr;
    int (*choose_)(void *, size_t, void *) = nullptr;
};
