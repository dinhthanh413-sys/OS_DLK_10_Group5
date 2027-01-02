#include "../csv/csv.h"
#include "../core/banker.h"
#include "../core/detection.h"
#include "../core/recovery.h"

#include <QApplication>
#include <QComboBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMainWindow>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <stdexcept>

using namespace osdlk;

enum class Mode { Banker, Detection, Recovery };

// Một khu vực làm việc. Không viết thuật toán ở đây, chỉ gọi module chung.
class Page : public QWidget {
public:
    explicit Page(Mode mode) : mode_(mode)
    {
        auto *layout = new QVBoxLayout(this);

        auto *top = new QHBoxLayout;
        processes_ = spin(5);
        resources_ = spin(3);
        top->addWidget(new QLabel("Số tiến trình:"));
        top->addWidget(processes_);
        top->addWidget(new QLabel("Số loại tài nguyên:"));
        top->addWidget(resources_);
        button(top, "Tạo bảng", [this] { createTables(); });
        top->addStretch();
        layout->addLayout(top);

        available_ = table(layout, "Available", 1);
        available_->setMaximumHeight(80);

        auto *matrices = new QHBoxLayout;
        auto *left = new QVBoxLayout;
        auto *right = new QVBoxLayout;
        allocation_ = table(left, "Allocation", 3);
        second_ = table(right, mode == Mode::Banker ? "Max" : "Request", 3);
        matrices->addLayout(left);
        matrices->addLayout(right);
        layout->addLayout(matrices, 3);

        auto *actions = new QHBoxLayout;
        button(actions, "Import CSV", [this] { importCsv(); });
        button(actions, "Export CSV", [this] { exportCsv(); });
        actions->addStretch();
        if (mode == Mode::Recovery) {
            victim_ = new QComboBox;
            actions->addWidget(new QLabel("Tiến trình cần kết thúc:"));
            actions->addWidget(victim_);
            button(actions, "Kết thúc tiến trình", [this] { terminateSelected(); });
        }
        button(actions, "Chạy", [this] { run(); });
        layout->addLayout(actions);

        output_ = new QPlainTextEdit;
        output_->setReadOnly(true);
        output_->setPlaceholderText("Kết quả từng bước hiển thị ở đây.");
        layout->addWidget(output_, 2);

        createTables();
    }

private:
    Mode mode_;
    QSpinBox *processes_, *resources_;
    QTableWidget *available_, *allocation_, *second_;
    QPlainTextEdit *output_;
    DetectionResult detection_;
    bool hasDetection_ = false;
    SafetyResult safety_;
    bool hasSafety_ = false;
    RecoveryResult recovery_;
    bool hasRecovery_ = false;
    QComboBox *victim_ = nullptr;

    void resetResults()
    {
        hasDetection_ = hasSafety_ = hasRecovery_ = false;
    }

    static QSpinBox *spin(int value)
    {
        auto *box = new QSpinBox;
        box->setRange(1, 100);
        box->setValue(value);
        return box;
    }

    template <class F>
    void button(QHBoxLayout *layout, const QString &text, F action)
    {
        auto *b = new QPushButton(text);
        connect(b, &QPushButton::clicked, this, action);
        layout->addWidget(b);
    }

    QTableWidget *table(QVBoxLayout *layout, const QString &title, int stretch)
    {
        auto *t = new QTableWidget;
        t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        connect(t, &QTableWidget::itemChanged, this,
                [this] { resetResults(); });
        layout->addWidget(new QLabel(title));
        layout->addWidget(t, stretch);
        return t;
    }

    static void fill(QTableWidget *t, const QStringList &rows,
                     const QStringList &columns, const Matrix &values = {})
    {
        t->clear();
        t->setRowCount(rows.size());
        t->setColumnCount(columns.size());
        t->setVerticalHeaderLabels(rows);
        t->setHorizontalHeaderLabels(columns);
        for (int i = 0; i < rows.size(); ++i)
            for (int j = 0; j < columns.size(); ++j) {
                const Resource v = values.empty() ? 0 : values[i][j];
                t->setItem(i, j, new QTableWidgetItem(QString::number(v)));
            }
    }

    void createTables()
    {
        QStringList p, r;
        for (int i = 0; i < processes_->value(); ++i) p << QString("P%1").arg(i);
        for (int j = 0; j < resources_->value(); ++j) r << QString("R%1").arg(j);
        fill(available_, {"Available"}, r);
        fill(allocation_, p, r);
        fill(second_, p, r);
        resetResults();
        if (victim_) victim_->clear();
        output_->clear();
    }

    static Matrix read(const QTableWidget *t, const QString &name)
    {
        Matrix m(t->rowCount(), Vector(t->columnCount()));
        for (int i = 0; i < t->rowCount(); ++i)
            for (int j = 0; j < t->columnCount(); ++j) {
                bool ok = false;
                const auto *item = t->item(i, j);
                const qlonglong v = item ? item->text().trimmed().toLongLong(&ok) : 0;
                if (!ok || v < 0)
                    throw std::runtime_error(
                        QString("%1, hàng %2, cột %3: cần số nguyên không âm.")
                            .arg(name).arg(i + 1).arg(j + 1).toStdString());
                m[i][j] = v;
            }
        return m;
    }

    ResourceState readState() const
    {
        ResourceState s;
        for (int i = 0; i < allocation_->rowCount(); ++i)
            s.processIds.push_back(
                allocation_->verticalHeaderItem(i)->text().toStdString());
        for (int j = 0; j < allocation_->columnCount(); ++j)
            s.resourceIds.push_back(
                allocation_->horizontalHeaderItem(j)->text().toStdString());
        s.available = read(available_, "Available")[0];
        s.allocation = read(allocation_, "Allocation");
        return s;
    }

    void show(const ResourceState &s, const Matrix &second)
    {
        QStringList p, r;
        for (const auto &id : s.processIds) p << QString::fromStdString(id);
        for (const auto &id : s.resourceIds) r << QString::fromStdString(id);
        processes_->setValue(p.size());
        resources_->setValue(r.size());
        fill(available_, {"Available"}, r, {s.available});
        fill(allocation_, p, r, s.allocation);
        fill(second_, p, r, second);
        resetResults();
        if (victim_) victim_->clear();
    }

    bool report(const ValidationResult &check)
    {
        for (const auto &e : check.errors)
            output_->appendPlainText("Lỗi: " + QString::fromStdString(e));
        return check.valid;
    }

    void importCsv()
    {
        const QString file = QFileDialog::getOpenFileName(
            this, "Import CSV", {}, "CSV (*.csv)");
        if (file.isEmpty()) return;
        output_->clear();
        try {
            const std::filesystem::path path(file.toStdWString());
            if (mode_ == Mode::Banker) {
                const BankerInput in = importBankerCSV(path);
                // Kiểm tra trước, dữ liệu sai thì giữ nguyên bảng.
                if (!report(validateBankerInput(in))) return;
                show(in.state, in.max);
                output_->appendPlainText("Đã nạp dữ liệu.");
            } else {
                const DetectionInput in = importDetectionCSV(path);
                // Kiểm tra trước, dữ liệu sai thì giữ nguyên bảng.
                if (!report(validateDetectionInput(in))) return;
                show(in.state, in.request);
                output_->appendPlainText("Đã nạp dữ liệu.");
            }
        } catch (const std::exception &e) {
            output_->appendPlainText(QString("Lỗi: ") + e.what());
        }
    }

    void exportCsv()
    {
        const bool ready = mode_ == Mode::Banker      ? hasSafety_
                         : mode_ == Mode::Detection ? hasDetection_
                                                    : hasRecovery_;
        if (!ready) {
            output_->appendPlainText("Chưa có kết quả để Export.");
            return;
        }
        const QString file = QFileDialog::getSaveFileName(
            this, "Export CSV", "result.csv", "CSV (*.csv)");
        if (file.isEmpty()) return;
        try {
            const std::filesystem::path path(file.toStdWString());
            if (mode_ == Mode::Banker) exportBankerCSV(safety_, path);
            else if (mode_ == Mode::Detection) exportDetectionCSV(detection_, path);
            else exportRecoveryCSV(recovery_, path);
            output_->appendPlainText("Đã lưu kết quả.");
        } catch (const std::exception &e) {
            output_->appendPlainText(QString("Lỗi: ") + e.what());
        }
    }

    void run()
    {
        output_->clear();
        try {
            if (mode_ == Mode::Banker) {
                const BankerInput in{readState(), read(second_, "Max")};
                hasSafety_ = false;
                if (!report(validateBankerInput(in))) return;
                safety_ = checkSafety(in);
                if (safety_.need.empty()) {
                    output_->appendPlainText("Lỗi: dữ liệu không hợp lệ.");
                    return;
                }
                hasSafety_ = true;
                showSafety(in.state);
                return;
            }
            const DetectionInput in{readState(), read(second_, "Request")};
            if (!report(validateDetectionInput(in))) return;
            detection_ = detectDeadlock(in);
            hasDetection_ = true;
            showDetection(in.state);
            if (mode_ == Mode::Recovery) refreshVictims(in.state);
        } catch (const std::exception &e) {
            output_->appendPlainText(QString("Lỗi: ") + e.what());
        }
    }

    void showSafety(const ResourceState &s)
    {
        auto name = [&s](std::size_t i) {
            return QString::fromStdString(s.processIds[i]);
        };
        output_->appendPlainText("Need = Max - Allocation:");
        for (std::size_t i = 0; i < safety_.need.size(); ++i)
            output_->appendPlainText("  " + name(i) + ": " + join(safety_.need[i]));
        int step = 1;
        for (const auto &t : safety_.trace) {
            QStringList finish;
            for (const bool done : t.finish) finish << (done ? "T" : "F");
            output_->appendPlainText(
                QString("Bước %1: %2, Work %3 → %4, Finish [%5]")
                    .arg(step++)
                    .arg(name(t.processIndex), join(t.workBefore),
                         join(t.workAfter), finish.join(", ")));
        }
        if (!safety_.safe) {
            output_->appendPlainText("KHÔNG AN TOÀN: không có chuỗi an toàn.");
            return;
        }
        QStringList sequence;
        for (std::size_t i : safety_.safeSequence) sequence << name(i);
        output_->appendPlainText("AN TOÀN. Chuỗi an toàn: " + sequence.join(" → "));
    }

    // Gợi ý sẵn tiến trình deadlock đang giữ nhiều tài nguyên nhất.
    void refreshVictims(const ResourceState &s)
    {
        victim_->clear();
        for (const auto &id : s.processIds)
            victim_->addItem(QString::fromStdString(id));
        int best = -1;
        Resource most = 0;
        for (std::size_t i : detection_.deadlockedProcesses) {
            Resource total = 0;
            for (Resource x : s.allocation[i]) total += x;
            const int row = static_cast<int>(i);
            victim_->setItemText(row, victim_->itemText(row) + " (Deadlock)");
            if (best < 0 || total > most) {
                best = row;
                most = total;
            }
        }
        if (best >= 0) victim_->setCurrentIndex(best);
    }

    void terminateSelected()
    {
        output_->clear();
        try {
            const DetectionInput in{readState(), read(second_, "Request")};
            if (!report(validateDetectionInput(in))) return;
            const int row = victim_->currentIndex();
            if (row < 0) {
                output_->appendPlainText("Hãy bấm Chạy rồi chọn tiến trình.");
                return;
            }
            const RecoveryResult result =
                terminateProcess(in, static_cast<std::size_t>(row));
            if (!result.success) {
                output_->appendPlainText(
                    "Từ chối: tiến trình này không bị deadlock.");
                return;
            }
            show(result.stateAfter.state, result.stateAfter.request);
            recovery_ = result;
            detection_ = result.detectionAfter;
            hasRecovery_ = hasDetection_ = true;
            refreshVictims(result.stateAfter.state);
            output_->appendPlainText(
                QString("Đã kết thúc %1, thu hồi %2. Available mới: %3")
                    .arg(QString::fromStdString(result.terminatedProcessId),
                         join(result.releasedResources),
                         join(result.stateAfter.state.available)));
            showDetection(result.stateAfter.state);
        } catch (const std::exception &e) {
            output_->appendPlainText(QString("Lỗi: ") + e.what());
        }
    }

    static QString join(const Vector &v)
    {
        QStringList parts;
        for (Resource x : v) parts << QString::number(x);
        return "(" + parts.join(", ") + ")";
    }

    void showDetection(const ResourceState &s)
    {
        auto name = [&s](std::size_t i) {
            return QString::fromStdString(s.processIds[i]);
        };
        int step = 1;
        for (const TraceStep &t : detection_.trace)
            output_->appendPlainText(
                QString("Bước %1: %2 hoàn thành, Work %3 → %4")
                    .arg(step++)
                    .arg(name(t.processIndex), join(t.workBefore), join(t.workAfter)));
        if (!detection_.hasDeadlock) {
            output_->appendPlainText("Không có deadlock.");
            return;
        }
        QStringList stuck;
        for (std::size_t i : detection_.deadlockedProcesses) stuck << name(i);
        output_->appendPlainText("Deadlock: " + stuck.join(", "));
    }
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QMainWindow window;
    window.setWindowTitle("OS_DLK_10 - Deadlock Simulator");
    window.resize(1000, 650);

    auto *tabs = new QTabWidget;
    tabs->addTab(new Page(Mode::Banker), "Banker");
    tabs->addTab(new Page(Mode::Detection), "Detection");
    tabs->addTab(new Page(Mode::Recovery), "Recovery");
    window.setCentralWidget(tabs);
    window.show();

    return app.exec();
}
