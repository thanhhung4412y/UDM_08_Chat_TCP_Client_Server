#include "connectiondialog.h"
#include "passworddialog.h"
#include "recoverydialog.h"
#include "sessionconnection.h"
#include <QtTest>
#include <QAction>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <memory>

namespace {
const QString GoodPassword = "Only-test-password-123!";

// Builds a fresh dialog already switched to `mode` with every field a valid value,
// so each case below only has to break the one field it is about.
std::unique_ptr<ConnectionDialog> makeDialog(int mode) {
    auto dialog = std::make_unique<ConnectionDialog>();
    dialog->findChild<QComboBox *>("authMode")->setCurrentIndex(mode);
    dialog->findChild<QLineEdit *>("usernameInput")->setText("Alice");
    dialog->findChild<QLineEdit *>("hostInput")->setText("127.0.0.1");
    dialog->findChild<QLineEdit *>("passwordInput")->setText(GoodPassword);
    dialog->findChild<QLineEdit *>("confirmPasswordInput")->setText(GoodPassword);
    return dialog;
}
void submit(ConnectionDialog &dialog) {
    dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
}
QString errorText(ConnectionDialog &dialog) {
    return dialog.findChild<QLabel *>("connectionError")->text();
}
}

class DialogTests : public QObject {
    Q_OBJECT
    QTemporaryDir settingsRoot{QDir::currentPath() + "/dialog-settings-XXXXXX"};
private slots:
    void initTestCase() {
        QVERIFY(settingsRoot.isValid());
        QCoreApplication::setOrganizationName("ChatTCP1-Dialog-Tests");
        QCoreApplication::setApplicationName("DialogTests");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsRoot.path());
    }
    // Each of the five account actions must show exactly the fields it needs.
    void authModeMatrixShowsOnlyNeededFields() {
        ConnectionDialog dialog;
        auto *mode = dialog.findChild<QComboBox *>("authMode");
        auto *confirm = dialog.findChild<QLineEdit *>("confirmPasswordInput");
        auto *email = dialog.findChild<QLineEdit *>("emailInput");
        auto *recovery = dialog.findChild<QLineEdit *>("recoveryCodeInput");
        QVERIFY(mode && confirm && email && recovery);
        QCOMPARE(mode->count(), 5);
        //                         confirm  email  recovery
        const bool expected[5][3] = {{false, false, false},  // login
                                     {true, true, false},    // register
                                     {true, false, true},    // backup-code reset
                                     {true, true, false},    // email reset
                                     {false, true, false}};  // link email to old account
        for (int i = 0; i < 5; ++i) {
            mode->setCurrentIndex(i);
            QCOMPARE(!confirm->isHidden(), expected[i][0]);
            QCOMPARE(!email->isHidden(), expected[i][1]);
            QCOMPARE(!recovery->isHidden(), expected[i][2]);
        }
        mode->setCurrentIndex(0);
        QVERIFY(confirm->isHidden() && email->isHidden() && recovery->isHidden());
    }
    void validationMessagesForEachMode() {
        { auto d = makeDialog(0); d->findChild<QLineEdit *>("passwordInput")->setText("1234567"); submit(*d);
          QVERIFY(d->result() != QDialog::Accepted); QVERIFY(errorText(*d).contains("8-128")); }
        { auto d = makeDialog(1); d->findChild<QLineEdit *>("emailInput")->setText("a@example.com");
          d->findChild<QLineEdit *>("confirmPasswordInput")->setText("Different-password-123!"); submit(*d);
          QVERIFY(d->result() != QDialog::Accepted); const auto t = errorText(*d);
          QVERIFY(t.contains("khop") || t.contains(QString::fromUtf8("khớp"))); }
        { auto d = makeDialog(2); d->findChild<QLineEdit *>("recoveryCodeInput")->setText("abc"); submit(*d);
          QVERIFY(d->result() != QDialog::Accepted); QVERIFY(errorText(*d).contains("64")); }
        { auto d = makeDialog(3); d->findChild<QLineEdit *>("emailInput")->setText("not-an-email"); submit(*d);
          QVERIFY(d->result() != QDialog::Accepted); QVERIFY(errorText(*d).contains("email", Qt::CaseInsensitive)); }
        { auto d = makeDialog(4); d->findChild<QLineEdit *>("emailInput")->setText("not-an-email"); submit(*d);
          QVERIFY(d->result() != QDialog::Accepted); QVERIFY(errorText(*d).contains("email", Qt::CaseInsensitive)); }
    }
    // The profile handed to SessionConnection must carry the flags of the chosen action only.
    void acceptedProfileCarriesOnlyTheChosenAction() {
        { auto d = makeDialog(0); submit(*d); QCOMPARE(d->result(), int(QDialog::Accepted));
          const auto p = d->profile(); QVERIFY(!p.registerAccount && !p.resetPassword && !p.emailReset && !p.emailBind); }
        { auto d = makeDialog(1); d->findChild<QLineEdit *>("emailInput")->setText(" User@Example.com "); submit(*d);
          QCOMPARE(d->result(), int(QDialog::Accepted));
          const auto p = d->profile(); QVERIFY(p.registerAccount); QCOMPARE(p.email, "user@example.com"); }
        { auto d = makeDialog(2); d->findChild<QLineEdit *>("recoveryCodeInput")->setText(QString(64, 'a')); submit(*d);
          QCOMPARE(d->result(), int(QDialog::Accepted));
          const auto p = d->profile(); QVERIFY(p.resetPassword && !p.registerAccount); QCOMPARE(p.recoveryCode, QString(64, 'a')); }
        { auto d = makeDialog(3); d->findChild<QLineEdit *>("emailInput")->setText("user@example.com"); submit(*d);
          QCOMPARE(d->result(), int(QDialog::Accepted));
          const auto p = d->profile(); QVERIFY(p.emailReset && !p.emailBind && !p.registerAccount); }
        { auto d = makeDialog(4); d->findChild<QLineEdit *>("emailInput")->setText("user@example.com"); submit(*d);
          QCOMPARE(d->result(), int(QDialog::Accepted));
          const auto p = d->profile(); QVERIFY(p.emailBind && !p.emailReset && !p.registerAccount && !p.resetPassword); }
    }
    // Secrets typed for one action must never leak into another one.
    void switchingModeClearsSecretsAndHidesThemAgain() {
        ConnectionDialog dialog;
        auto *mode = dialog.findChild<QComboBox *>("authMode");
        auto *password = dialog.findChild<QLineEdit *>("passwordInput");
        auto *confirm = dialog.findChild<QLineEdit *>("confirmPasswordInput");
        auto *recovery = dialog.findChild<QLineEdit *>("recoveryCodeInput");
        const QString loginHint = password->placeholderText();
        mode->setCurrentIndex(2);
        password->setText("secret-pass"); confirm->setText("secret-pass"); recovery->setText("abcdef");
        auto *toggle = password->findChild<QAction *>("toggle_passwordInput"); QVERIFY(toggle);
        toggle->trigger(); QCOMPARE(password->echoMode(), QLineEdit::Normal);
        const QString resetHint = password->placeholderText();
        mode->setCurrentIndex(1);
        QVERIFY(password->text().isEmpty()); QVERIFY(confirm->text().isEmpty()); QVERIFY(recovery->text().isEmpty());
        QCOMPARE(password->echoMode(), QLineEdit::Password); QVERIFY(!toggle->isChecked());
        QVERIFY(resetHint != loginHint);               // "new password" hint in reset modes
        mode->setCurrentIndex(3); QCOMPARE(password->placeholderText(), resetHint);
    }
    void passwordDialogRefusesBadInputBeforeAnyNetworkCall() {
        QSslSocket socket; JsonChannel channel(&socket);
        SessionConnection connection(&socket, &channel, {"Alice", "127.0.0.1", 12345, GoodPassword, false});
        bool allowed = false;
        PasswordDialog dialog(&connection, [&] { return allowed; });
        auto *old = dialog.findChild<QLineEdit *>("currentPassword"); auto *next = dialog.findChild<QLineEdit *>("newPassword");
        auto *confirm = dialog.findChild<QLineEdit *>("confirmNewPassword");
        auto *button = dialog.findChild<QPushButton *>("submitPasswordChange"); auto *status = dialog.findChild<QLabel *>("passwordStatus");
        QVERIFY(old && next && confirm && button && status);
        QSignalSpy changed(&connection, &SessionConnection::passwordChanged);
        // 1) not allowed (not logged in, or a video is transferring): nothing is sent, fields stay.
        old->setText(GoodPassword); next->setText("Brand-new-password-456!"); confirm->setText("Brand-new-password-456!");
        button->click(); QVERIFY(!status->text().isEmpty()); QVERIFY(button->isEnabled()); QCOMPARE(old->text(), GoodPassword);
        // 2) new password equal to the current one.
        allowed = true; next->setText(GoodPassword); confirm->setText(GoodPassword); button->click();
        QVERIFY(status->text().contains("khac") || status->text().contains(QString::fromUtf8("khác")));
        // 3) new password too short.
        next->setText("1234567"); confirm->setText("1234567"); button->click(); QVERIFY(status->text().contains("8-128"));
        QVERIFY(button->isEnabled()); QCOMPARE(changed.size(), 0);
    }
    void recoveryDialogShowsCodeOnceAndRecoversFromFailure() {
        QSslSocket socket; JsonChannel channel(&socket);
        SessionConnection connection(&socket, &channel, {"Alice", "127.0.0.1", 12345, GoodPassword, false});
        RecoveryDialog dialog(&connection);
        auto *code = dialog.findChild<QLineEdit *>("generatedRecoveryCode"); auto *password = dialog.findChild<QLineEdit *>("recoveryCurrentPassword");
        auto *generate = dialog.findChild<QPushButton *>("generateRecovery");
        QVERIFY(code && password && generate); QVERIFY(code->isHidden()); QVERIFY(code->isReadOnly());
        QCOMPARE(password->echoMode(), QLineEdit::Password);
        const auto labels = dialog.findChildren<QLabel *>(); QVERIFY(labels.size() >= 2);
        // Not logged in: the request fails immediately and the form must become usable again.
        password->setText(GoodPassword); generate->click();
        QVERIFY(generate->isEnabled()); QVERIFY(password->isEnabled()); QVERIFY(code->isHidden());
        QVERIFY(!labels.at(1)->text().isEmpty());
        // A created code is displayed, the typed password is wiped.
        const QString value(64, 'a');
        connection.recoveryCreated(value);
        QVERIFY(!code->isHidden()); QCOMPARE(code->text(), value); QVERIFY(password->text().isEmpty());
        // A later failure keeps the dialog usable.
        connection.recoveryFailed("x"); QVERIFY(generate->isEnabled()); QCOMPARE(labels.at(1)->text(), "x");
    }
};
QTEST_MAIN(DialogTests)
#include "dialog_tests.moc"
