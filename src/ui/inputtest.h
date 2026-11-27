#pragma once

#include "pinyinengine.h"

#include <QDoubleValidator>
#include <QEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QStackedWidget>
#include <QStyle>
#include <QVBoxLayout>
#include <QVector>
#include <QWidget>
#include <functional>

class InputTestPage : public QWidget {
public:
    explicit InputTestPage(QWidget *parent = nullptr) : QWidget(parent)
    {
        setObjectName("inputTestPage");
        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(24, 18, 24, 18);
        root->setSpacing(14);
        auto *heading = new QHBoxLayout;
        auto *title = new QLabel("键盘输入测试");
        title->setObjectName("inputTitle");
        heading->addWidget(title);
        heading->addWidget(label("触摸输入 · 外接键盘", "muted"), 1);
        auto *clear = action("清空全部", "clearInputs", [this]() {
            clearComposition();
            for (auto *edit : fields_) edit->clear();
        });
        heading->addWidget(clear);
        root->addLayout(heading);

        auto *form = new QFrame;
        form->setObjectName("inputForm");
        auto *grid = new QGridLayout(form);
        grid->setContentsMargins(20, 10, 20, 10);
        grid->setHorizontalSpacing(24);
        grid->setVerticalSpacing(12);
        name_ = field("nameInput", "名称", "例如 Heli-01", 64, grid, 0, 0);
        note_ = field("noteInput", "备注", "输入说明或备注", 128, grid, 0, 1);
        count_ = field("countInput", "数量", "0 – 999999999", 9, grid, 1, 0);
        count_->setValidator(new QIntValidator(0, 999999999, count_));
        count_->setProperty("numeric", true);
        count_->setInputMethodHints(Qt::ImhDigitsOnly);
        value_ = field("valueInput", "数值", "支持负数，最多三位小数", 16, grid, 1, 1);
        auto *validator = new QDoubleValidator(-999999, 999999, 3, value_);
        validator->setNotation(QDoubleValidator::StandardNotation);
        validator->setLocale(QLocale::c());
        value_->setValidator(validator);
        value_->setProperty("numeric", true);
        value_->setProperty("decimal", true);
        value_->setInputMethodHints(Qt::ImhFormattedNumbersOnly);
        grid->setColumnStretch(0, 1);
        grid->setColumnStretch(1, 1);
        root->addWidget(form);

        preview_ = label("", "muted");
        preview_->setObjectName("inputPreview");
        preview_->setTextFormat(Qt::PlainText);
        preview_->setWordWrap(true);
        root->addWidget(preview_);
        root->addStretch(1);

        keyboard_ = new QFrame;
        keyboard_->setObjectName("screenKeyboard");
        auto *keyboardLayout = new QVBoxLayout(keyboard_);
        keyboardLayout->setContentsMargins(16, 12, 16, 14);
        keyboardLayout->setSpacing(10);
        auto *toolbar = new QHBoxLayout;
        context_ = label("", "keyboardContext");
        toolbar->addWidget(context_);
        hint_ = label("", "keyboardHint");
        hint_->setTextFormat(Qt::PlainText);
        toolbar->addWidget(hint_, 1);
        languageKey_ = action("EN / 中", "languageKey", [this]() { toggleLanguage(); });
        toolbar->addWidget(languageKey_);
        toolbar->addWidget(action("收起  ﹀", "hideKeyboardKey", [this]() { keyboard_->hide(); }));
        keyboardLayout->addLayout(toolbar);
        candidateBar_ = new QFrame;
        candidateBar_->setObjectName("candidateBar");
        candidateBar_->setFixedHeight(48);
        auto *candidateLayout = new QHBoxLayout(candidateBar_);
        candidateLayout->setContentsMargins(0, 0, 0, 0);
        candidateLayout->setSpacing(6);
        spellingLabel_ = label("", "keyboardHint");
        spellingLabel_->setObjectName("pinyinPreedit");
        spellingLabel_->setTextFormat(Qt::PlainText);
        spellingLabel_->setFixedWidth(155);
        candidateLayout->addWidget(spellingLabel_);
        for (int i = 0; i < 5; ++i) {
            auto *button = action("", qPrintable(QString("candidate%1").arg(i)), [this, i]() {
                selectCandidate(candidatePage_ * 5 + i);
            }, "candidate");
            button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
            candidateKeys_.append(button);
            candidateLayout->addWidget(button, 1);
        }
        previousCandidates_ = action("‹", "previousCandidates", [this]() {
            if (candidatePage_ > 0) --candidatePage_;
            refreshCandidates();
        });
        nextCandidates_ = action("›", "nextCandidates", [this]() {
            if ((candidatePage_ + 1) * 5 < candidates_.size()) ++candidatePage_;
            refreshCandidates();
        });
        candidateLayout->addWidget(previousCandidates_);
        candidateLayout->addWidget(nextCandidates_);
        keyboardLayout->addWidget(candidateBar_);
        pages_ = new QStackedWidget;
        pages_->setObjectName("keyboardPages");
        pages_->addWidget(textKeyboard());
        pages_->addWidget(numberKeyboard());
        keyboardLayout->addWidget(pages_);
        root->addWidget(keyboard_);
        root->addWidget(label("测试内容仅在本页展示，不会控制设备或保存。", "footnote"));

        setStyleSheet(
            "QWidget#inputTestPage { background: #f2f5fa; }"
            "QWidget#inputTestPage QLabel { color: #25354e; font-weight: normal; }"
            "QWidget#inputTestPage QLabel#inputTitle { font-size: 25px; font-weight: bold; }"
            "QWidget#inputTestPage QLabel[role='muted'] { color: #748198; font-size: 15px; }"
            "QWidget#inputTestPage QLabel[role='fieldLabel'] { font-size: 16px; color: #53647e; }"
            "QWidget#inputTestPage QLabel[role='footnote'] { font-size: 13px; color: #8a96a9; }"
            "QFrame#inputForm { background: white; border: 1px solid #e2e8f1; border-radius: 16px; }"
            "QWidget#inputTestPage QLineEdit { background: #f5f7fb; border: 2px solid #e8edf5;"
            " border-radius: 10px; padding: 6px 14px; color: #1e304b; font-size: 21px; selection-background-color: #bfd7ff; }"
            "QWidget#inputTestPage QLineEdit:focus { background: #ffffff; border-color: #4f8cff; }"
            "QFrame#screenKeyboard { background: #dfe6f1; border: 1px solid #d2dce9; border-radius: 18px; }"
            "QWidget#inputTestPage QLabel[role='keyboardContext'] { color: #263e61; font-size: 17px; font-weight: bold; }"
            "QWidget#inputTestPage QLabel[role='keyboardHint'] { color: #647795; font-size: 14px; }"
            "QWidget#inputTestPage QPushButton { background: #e8eef7; border: 1px solid #d9e2ef;"
            " border-radius: 9px; padding: 8px 14px; color: #476082; font-size: 16px; }"
            "QWidget#inputTestPage QPushButton[key='true'] { background: #ffffff; border: 1px solid #ccd6e5;"
            " border-bottom: 3px solid #bac7da; font-size: 23px; padding: 4px; color: #233750; }"
            "QWidget#inputTestPage QPushButton[role='utility'] { background: #cbd7e8; color: #3f5576; font-size: 18px; }"
            "QWidget#inputTestPage QPushButton[role='primary'] { background: #397bea; border-color: #2867d1; color: white; font-size: 18px; }"
            "QWidget#inputTestPage QPushButton:pressed { background: #b9d4ff; border-color: #84b4ff; }"
            "QWidget#inputTestPage QPushButton:disabled { background: #d9e1ed; border-color: #d2dbe8; color: #a8b5c8; }"
            "QWidget#inputTestPage QPushButton[shiftActive='true'] { background: #397bea; color: white; }"
            "QWidget#inputTestPage QPushButton[role='candidate'] { background: #f8fbff; color: #24548e; font-size: 20px; padding: 4px; }"
            "QWidget#inputTestPage QPushButton:disabled[role='candidate'] { background: transparent; border-color: transparent; }"
        );
        active_ = name_;
        for (auto *edit : fields_) {
            connect(edit, &QLineEdit::textChanged, this, [this]() { updateState(); });
            connect(edit, &QLineEdit::cursorPositionChanged, this, [this]() { updateState(); });
        }
        updateState();
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        auto *edit = qobject_cast<QLineEdit *>(watched);
        if (edit && keyboard_) {
            if (event->type() == QEvent::FocusIn || event->type() == QEvent::MouseButtonPress) {
                if (active_ != edit) {
                    if (!commitPending()) { active_->setFocus(); return true; }
                    shift_ = 0; symbols_ = false;
                }
                active_ = edit;
                keyboard_->show();
                updateState();
            } else if (event->type() == QEvent::KeyPress) {
                auto *keyEvent = static_cast<QKeyEvent *>(event);
                const auto key = keyEvent->key();
                if (key == Qt::Key_Space && keyEvent->modifiers() == Qt::ControlModifier) {
                    toggleLanguage(); return true;
                }
                if (key == Qt::Key_Return || key == Qt::Key_Enter) { advance(); return true; }
                if (key == Qt::Key_Escape) {
                    if (!pending_.isEmpty()) clearComposition(); else keyboard_->hide();
                    return true;
                }
                if (chinese_ && !active_->property("numeric").toBool()
                    && !(keyEvent->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
                    if (key == Qt::Key_Backspace && !pending_.isEmpty()) { erase(); return true; }
                    if (!pending_.isEmpty() && key >= Qt::Key_1 && key <= Qt::Key_5) {
                        selectCandidate(candidatePage_ * 5 + key - Qt::Key_1); return true;
                    }
                    if (!pending_.isEmpty() && (key == Qt::Key_PageDown || key == Qt::Key_PageUp)) {
                        if (key == Qt::Key_PageDown) nextCandidates_->click(); else previousCandidates_->click();
                        return true;
                    }
                    const QString text = keyEvent->text();
                    if (!text.isEmpty() && text.at(0).unicode() >= 32 && text.at(0).unicode() < 127) {
                        if (text == " ") space(); else insertText(text);
                        return true;
                    }
                    if (!pending_.isEmpty() && (key == Qt::Key_Left || key == Qt::Key_Right)) {
                        moveCursor(key == Qt::Key_Right); return true;
                    }
                    if (!pending_.isEmpty() && key == Qt::Key_Delete) { clearComposition(); return true; }
                }
            }
        }
        return QWidget::eventFilter(watched, event);
    }

private:
    QLabel *label(const QString &text, const char *role)
    {
        auto *result = new QLabel(text);
        result->setProperty("role", role);
        return result;
    }

    QLineEdit *field(const QString &name, const QString &title, const QString &placeholder,
                     int maxLength, QGridLayout *grid, int row, int column)
    {
        auto *box = new QVBoxLayout;
        box->setSpacing(3);
        box->addWidget(label(title, "fieldLabel"));
        auto *edit = new QLineEdit(this);
        edit->setObjectName(name);
        edit->setProperty("title", title);
        edit->setPlaceholderText(placeholder);
        edit->setMaxLength(maxLength);
        edit->setMinimumHeight(32);
        edit->installEventFilter(this);
        box->addWidget(edit);
        grid->addLayout(box, row, column);
        fields_.append(edit);
        return edit;
    }

    QPushButton *action(const QString &text, const char *name, const std::function<void()> &fn,
                        const char *role = "utility", bool key = false)
    {
        auto *button = new QPushButton(text);
        button->setObjectName(name);
        button->setProperty("role", role);
        button->setProperty("key", key);
        button->setFocusPolicy(Qt::NoFocus);
        button->setMinimumWidth(0);
        if (key) button->setFixedHeight(48);
        connect(button, &QPushButton::clicked, this, fn);
        return button;
    }

    QPushButton *character(const QString &text)
    {
        auto *button = action(text, "characterKey", []() {}, "character", true);
        button->setProperty("character", text);
        button->setProperty("inputCharacter", text);
        connect(button, &QPushButton::clicked, this, [this, button]() {
            if (!active_) return;
            const QString text = button->property("inputCharacter").toString();
            insertText(text);
            if (shift_ == 1 && text.at(0).isLetter()) { shift_ = 0; updateState(); }
        });
        return button;
    }

    QPushButton *backspace()
    {
        auto *button = action("⌫", "backspaceKey", [this]() { erase(); }, "utility", true);
        button->setToolTip("退格 · 长按连续删除");
        button->setAutoRepeat(true);
        button->setAutoRepeatDelay(400);
        button->setAutoRepeatInterval(70);
        return button;
    }

    QWidget *textKeyboard()
    {
        auto *page = new QWidget;
        auto *root = new QVBoxLayout(page);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(7);
        const QStringList rows = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
        for (int row = 0; row < rows.size(); ++row) {
            auto *layout = new QHBoxLayout;
            layout->setSpacing(7);
            if (row == 1) layout->addSpacing(40);
            if (row == 2) {
                shiftKey_ = action("⇧", "capsKey", [this]() { shift_ = (shift_ + 1) % 3; updateState(); }, "utility", true);
                layout->addWidget(shiftKey_, 14);
            }
            for (const QChar c : rows[row]) {
                auto *button = character(QString(c));
                letterKeys_.append(button);
                layout->addWidget(button, 10);
            }
            if (row == 1) layout->addSpacing(40);
            if (row == 2) layout->addWidget(backspace(), 14);
            root->addLayout(layout);
        }
        auto *bottom = new QHBoxLayout;
        bottom->setSpacing(7);
        symbolKey_ = action("123 / #+=", "symbolsKey", [this]() { symbols_ = !symbols_; updateState(); }, "utility", true);
        bottom->addWidget(symbolKey_, 18);
        bottom->addWidget(character(","), 8);
        spaceKey_ = action("空格", "spaceKey", [this]() { space(); }, "character", true);
        bottom->addWidget(spaceKey_, 48);
        bottom->addWidget(character("."), 8);
        bottom->addWidget(action("‹", "cursorLeftKey", [this]() { moveCursor(false); }, "utility", true), 7);
        bottom->addWidget(action("›", "cursorRightKey", [this]() { moveCursor(true); }, "utility", true), 7);
        textNext_ = action("下一项 →", "nextInputKey", [this]() { advance(); }, "primary", true);
        bottom->addWidget(textNext_, 18);
        root->addLayout(bottom);
        return page;
    }

    QWidget *numberKeyboard()
    {
        auto *page = new QWidget;
        auto *layout = new QHBoxLayout(page);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(24);
        auto *description = new QVBoxLayout;
        description->addWidget(label("数字输入", "keyboardContext"));
        numberHint_ = label("", "keyboardHint");
        numberHint_->setWordWrap(true);
        description->addWidget(numberHint_);
        description->addStretch();
        description->addWidget(action("清空本项", "clearFieldKey", [this]() { if (active_) active_->clear(); }));
        layout->addLayout(description, 2);
        auto *grid = new QGridLayout;
        grid->setSpacing(7);
        for (int digit = 1; digit <= 9; ++digit) grid->addWidget(character(QString::number(digit)), (digit-1)/3, (digit-1)%3);
        decimalKey_ = character(".");
        grid->addWidget(decimalKey_, 3, 0);
        grid->addWidget(character("0"), 3, 1);
        signKey_ = action("+/−", "signKey", [this]() {
            if (!active_) return;
            const int cursor = active_->cursorPosition();
            const bool negative = active_->text().startsWith('-');
            active_->setCursorPosition(0);
            if (negative) active_->del(); else active_->insert("-");
            active_->setCursorPosition(qMax(0, cursor + (negative ? -1 : 1)));
        }, "utility", true);
        grid->addWidget(signKey_, 3, 2);
        grid->addWidget(backspace(), 0, 3);
        grid->addWidget(action("‹", "numberLeftKey", [this]() { if (active_) active_->cursorBackward(false); }, "utility", true), 1, 3);
        grid->addWidget(action("›", "numberRightKey", [this]() { if (active_) active_->cursorForward(false); }, "utility", true), 2, 3);
        numberNext_ = action("下一项 →", "numberNextKey", [this]() { advance(); }, "primary", true);
        grid->addWidget(numberNext_, 3, 3);
        for (int column = 0; column < 4; ++column) grid->setColumnStretch(column, 1);
        layout->addLayout(grid, 5);
        return page;
    }

    void advance()
    {
        if (!active_) return;
        if (!pending_.isEmpty()) { commitPending(); return; }
        if (!active_->text().isEmpty() && !active_->hasAcceptableInput()) {
            hint_->setText("请先完成当前数值");
            return;
        }
        const int next = fields_.indexOf(active_) + 1;
        if (next < fields_.size()) fields_[next]->setFocus();
        else { keyboard_->hide(); active_->clearFocus(); }
    }

    void updateState()
    {
        if (!active_ || !pages_) return;
        const bool numeric = active_->property("numeric").toBool();
        const bool decimal = active_->property("decimal").toBool();
        pages_->setCurrentIndex(numeric ? 1 : 0);
        candidateBar_->setVisible(chinese_ && !numeric);
        languageKey_->setEnabled(!numeric);
        languageKey_->setText(chinese_ ? "中 / EN" : "EN / 中");
        context_->setText(active_->property("title").toString() + (numeric ? " · 数字键盘" : (chinese_ ? " · 中文拼音" : " · 英文键盘")));
        hint_->setText(numeric ? (decimal ? "最多三位小数，可切换正负" : "仅输入整数")
                              : QString("%1 · %2 / %3").arg(symbols_ ? "数字与符号" : (shift_ == 2 ? "大写锁定" : (shift_ == 1 ? "单次大写" : "小写")))
                                    .arg(active_->text().size()).arg(active_->maxLength()));
        if (chinese_ && !numeric) hint_->setText("输入拼音 · 空格选词 · 1–5 选字");
        spaceKey_->setText(chinese_ && !pending_.isEmpty() ? "选第一个候选词" : "空格");
        const QString symbols = "1234567890!@#$%&*()_+-=/:;?";
        for (int i = 0; i < letterKeys_.size(); ++i) {
            auto *button = letterKeys_[i];
            const QString original = button->property("character").toString();
            const QString text = symbols_ ? QString(symbols.at(i)) : (shift_ ? original.toUpper() : original);
            button->setProperty("inputCharacter", text);
            button->setText(text == "&" ? "&&" : text);
        }
        symbolKey_->setText(symbols_ ? "ABC" : "123 / #+=");
        shiftKey_->setText(shift_ == 2 ? "⇪" : "⇧");
        shiftKey_->setEnabled(!symbols_ && !chinese_);
        shiftKey_->setProperty("shiftActive", shift_ != 0);
        shiftKey_->style()->unpolish(shiftKey_);
        shiftKey_->style()->polish(shiftKey_);
        decimalKey_->setEnabled(decimal && (!active_->text().contains('.') || active_->selectedText().contains('.')));
        signKey_->setEnabled(decimal);
        numberHint_->setText(decimal ? "范围 −999999 至 999999\n支持负数与三位小数" : "范围 0 至 999999999\n字母和符号不会进入此字段");
        const bool last = active_ == fields_.last();
        textNext_->setText(last ? "完成 ✓" : "下一项 →");
        numberNext_->setText(last ? "完成 ✓" : "下一项 →");
        QStringList filled;
        for (auto *edit : fields_) if (!edit->text().isEmpty())
            filled << edit->property("title").toString() + "：" + edit->text().left(30)
                      + (edit->hasAcceptableInput() ? "" : "（待完成）");
        preview_->setText(filled.isEmpty() ? "填写任意一项，下方会同步显示输入结果。" : filled.join("    ·    "));
    }

    void toggleLanguage()
    {
        if (!active_ || active_->property("numeric").toBool()) return;
        if (!commitPending()) return;
        if (!chinese_ && !pinyin_.initialize()) {
            hint_->setText("中文引擎不可用，请检查 libpinyin 和词库");
            return;
        }
        chinese_ = !chinese_;
        shift_ = 0;
        symbols_ = false;
        updateState();
        refreshCandidates();
    }

    void queryComposition()
    {
        candidates_ = pinyin_.search(pending_);
        candidatePage_ = 0;
        updateState();
        refreshCandidates();
    }

    void clearComposition()
    {
        pinyin_.reset();
        pending_.clear();
        candidates_.clear();
        candidatePage_ = 0;
        if (spellingLabel_) { updateState(); refreshCandidates(); }
    }

    void refreshCandidates()
    {
        const QString display = pending_.size() > 16 ? "…" + pending_.right(16) : pending_;
        spellingLabel_->setText(pending_.isEmpty() ? "请输入完整拼音" : display);
        spellingLabel_->setToolTip(pending_);
        for (int i = 0; i < candidateKeys_.size(); ++i) {
            const int index = candidatePage_ * 5 + i;
            auto *button = candidateKeys_[i];
            button->setEnabled(index < candidates_.size());
            button->setText(index < candidates_.size()
                                ? QString::number(i + 1) + " " + candidates_[index].text.left(8) : "");
            button->setToolTip(index < candidates_.size() ? candidates_[index].text : "");
        }
        previousCandidates_->setEnabled(candidatePage_ > 0);
        nextCandidates_->setEnabled((candidatePage_ + 1) * 5 < candidates_.size());
    }

    bool roomFor(const QString &text)
    {
        if (!active_) return false;
        if (active_->text().size() - active_->selectedText().size() + text.size() <= active_->maxLength()) return true;
        hint_->setText("已达到字数限制，请先删除部分内容");
        return false;
    }

    bool selectCandidate(int index)
    {
        if (index < 0 || index >= candidates_.size() || !roomFor(candidates_[index].text)) return false;
        const auto choice = pinyin_.choose(candidates_[index]);
        if (choice.consumed <= 0 || choice.consumed > pending_.size()) return false;
        active_->insert(choice.text);
        pending_.remove(0, choice.consumed);
        while (pending_.startsWith('\'')) pending_.remove(0, 1);
        queryComposition();
        return true;
    }

    bool commitPending()
    {
        while (!pending_.isEmpty()) {
            if (!candidates_.isEmpty()) {
                if (!selectCandidate(0)) return false;
            } else {
                if (!roomFor(pending_)) return false;
                active_->insert(pending_);
                clearComposition();
            }
        }
        return true;
    }

    void insertText(QString text)
    {
        if (!active_) return;
        if (chinese_ && !active_->property("numeric").toBool()) {
            const QChar c = text.size() == 1 ? text.at(0).toLower() : QChar();
            if ((c >= 'a' && c <= 'z') || (c == '\'' && !pending_.isEmpty())) {
                if (pending_.size() < 48) { pending_ += c; queryComposition(); }
                return;
            }
            if (!commitPending()) return;
            if (text == ",") text = "，";
            if (text == ".") text = "。";
        }
        active_->insert(text);
    }

    void space()
    {
        if (!active_) return;
        if (!pending_.isEmpty()) {
            if (!candidates_.isEmpty()) selectCandidate(candidatePage_ * 5); else commitPending();
        } else active_->insert(" ");
    }

    void erase()
    {
        if (!pending_.isEmpty()) { pending_.chop(1); queryComposition(); }
        else if (active_) active_->backspace();
    }

    void moveCursor(bool forward)
    {
        if (!active_ || !commitPending()) return;
        if (forward) active_->cursorForward(false); else active_->cursorBackward(false);
    }

    QVector<QLineEdit *> fields_;
    QVector<QPushButton *> letterKeys_;
    QLineEdit *name_ = nullptr, *note_ = nullptr, *count_ = nullptr, *value_ = nullptr, *active_ = nullptr;
    QLabel *preview_ = nullptr, *context_ = nullptr, *hint_ = nullptr, *numberHint_ = nullptr;
    QFrame *keyboard_ = nullptr;
    QStackedWidget *pages_ = nullptr;
    QPushButton *shiftKey_ = nullptr, *symbolKey_ = nullptr, *decimalKey_ = nullptr, *signKey_ = nullptr;
    QPushButton *textNext_ = nullptr, *numberNext_ = nullptr;
    int shift_ = 0;
    bool symbols_ = false;
    bool chinese_ = false;
    PinyinEngine pinyin_;
    QString pending_;
    QVector<PinyinEngine::Candidate> candidates_;
    int candidatePage_ = 0;
    QFrame *candidateBar_ = nullptr;
    QLabel *spellingLabel_ = nullptr;
    QVector<QPushButton *> candidateKeys_;
    QPushButton *languageKey_ = nullptr, *spaceKey_ = nullptr;
    QPushButton *previousCandidates_ = nullptr, *nextCandidates_ = nullptr;
};
