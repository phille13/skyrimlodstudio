#pragma once
#include <QWidget>
#include <QString>

class QVBoxLayout;

class StepPage : public QWidget {
    Q_OBJECT
public:
    explicit StepPage(const QString& title, const QString& subtitle, QWidget* parent=nullptr);
protected:
    // Pages add their controls here, below the title and separator.
    QVBoxLayout* body() const { return body_; }
private:
    QVBoxLayout* body_;
};
