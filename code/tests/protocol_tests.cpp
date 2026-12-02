#include <QBuffer>
#include <QImage>
#include "authprotocol.h"
#include "historyprotocol.h"
#include "videoprotocol.h"
#include "groupimageprotocol.h"
#include <QtTest>

class ProtocolTests : public QObject {
    Q_OBJECT
    static QString newId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }
    static QJsonObject message(const QString &to = {}) {
        return HistoryProtocol::stamp({{"type", to.isEmpty() ? "chat" : "private"},
                                       {"sender", "Alice"}, {"to", to}, {"text", "old"}});
    }
    static QJsonObject editNotice(const QJsonObject &p, const QString &text, int revision) {
        return {{"type", "message_edited"}, {"event_id", p.value("_event_id")}, {"sender", p.value("sender")},
                {"to", p.value("to").toString()}, {"kind", p.value("type")}, {"text", text},
                {"revision", revision}, {"edited_utc", "2026-01-01T00:00:00.000Z"}};
    }
    static QJsonObject receiptNotice(const QJsonObject &p, int state, int revision) {
        return {{"type", "message_receipt"}, {"event_id", p.value("_event_id")}, {"sender", p.value("sender")},
                {"to", p.value("to")}, {"state", state}, {"revision", revision}};
    }
    static QString jpegBase64(int width, int height) {
        QImage image(width, height, QImage::Format_RGB32);
        image.fill(Qt::green);
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "JPEG", 80);
        return QString::fromLatin1(bytes.toBase64());
    }
private slots:

    void messageAndEditableTypes() {
        for (const auto &t : {"chat", "private", "reply", "forward", "image", "sticker"})
            QVERIFY2(HistoryProtocol::messageType(t), t);
        for (const auto &t : {"video", "message_edited", "message_recalled", "users", ""})
            QVERIFY2(!HistoryProtocol::messageType(t), t);
        for (const auto &t : {"chat", "private", "reply", "forward"}) QVERIFY(HistoryProtocol::editableType(t));
        for (const auto &t : {"image", "sticker", "video", ""}) QVERIFY(!HistoryProtocol::editableType(t));
    }
    void validEditRules() {
        const auto p = message();
        QVERIFY(HistoryProtocol::validEdit(editNotice(p, "new", 1)));
        QVERIFY(HistoryProtocol::validEdit(editNotice(p, QString(4000, 'x'), 1)));
        QVERIFY(!HistoryProtocol::validEdit(editNotice(p, QString(4001, 'x'), 1)));
        QVERIFY(!HistoryProtocol::validEdit(editNotice(p, "   ", 1)));
        QVERIFY(!HistoryProtocol::validEdit(editNotice(p, "new", 0)));
        auto fraction = editNotice(p, "new", 1); fraction["revision"] = 1.5; QVERIFY(!HistoryProtocol::validEdit(fraction));
        auto text = editNotice(p, "new", 1); text["revision"] = "1"; QVERIFY(!HistoryProtocol::validEdit(text));
        auto image = editNotice(p, "new", 1); image["kind"] = "image"; QVERIFY(!HistoryProtocol::validEdit(image));
        auto nul = editNotice(p, "a", 1); nul["text"] = QString("a") + QChar(0) + "b"; QVERIFY(!HistoryProtocol::validEdit(nul));
        auto upper = editNotice(p, "new", 1); upper["event_id"] = p.value("_event_id").toString().toUpper();
        QVERIFY(!HistoryProtocol::validEdit(upper));
    }
    void withEditAppliesOnlyNewerRevisionsToTheRightMessage() {
        const auto p = message("Bob");
        auto once = HistoryProtocol::withEdit(p, editNotice(p, "v1", 1));
        QCOMPARE(once.value("text").toString(), "v1");
        QCOMPARE(once.value("_edit_revision").toDouble(), 1.0);
        QCOMPARE(HistoryProtocol::withEdit(once, editNotice(p, "same revision", 1)), once);
        QCOMPARE(HistoryProtocol::withEdit(once, editNotice(p, "older", 0)), once);
        QCOMPARE(HistoryProtocol::withEdit(once, editNotice(p, "v2", 2)).value("text").toString(), "v2");
        auto lower = editNotice(p, "v1", 1); lower["sender"] = "alice";
        QCOMPARE(HistoryProtocol::withEdit(p, lower).value("text").toString(), "v1");
        auto otherSender = editNotice(p, "x", 1); otherSender["sender"] = "Mallory"; QCOMPARE(HistoryProtocol::withEdit(p, otherSender), p);
        auto otherRoute = editNotice(p, "x", 1); otherRoute["to"] = "Carol"; QCOMPARE(HistoryProtocol::withEdit(p, otherRoute), p);
        auto otherKind = editNotice(p, "x", 1); otherKind["kind"] = "reply"; QCOMPARE(HistoryProtocol::withEdit(p, otherKind), p);
        auto recalled = HistoryProtocol::tombstone(p);
        QCOMPARE(HistoryProtocol::withEdit(recalled, editNotice(p, "revive", 9)), recalled);
        auto image = p; image["type"] = "image";
        QCOMPARE(HistoryProtocol::withEdit(image, editNotice(image, "x", 1)), image);
    }
    void validReceiptRules() {
        const auto p = message("Bob");
        QVERIFY(HistoryProtocol::validReceipt(receiptNotice(p, 1, 1)));
        QVERIFY(HistoryProtocol::validReceipt(receiptNotice(p, 3, 5)));
        QVERIFY(!HistoryProtocol::validReceipt(receiptNotice(p, 0, 1)));
        QVERIFY(!HistoryProtocol::validReceipt(receiptNotice(p, 4, 1)));
        QVERIFY(!HistoryProtocol::validReceipt(receiptNotice(p, 2, 0)));
        auto room = receiptNotice(p, 2, 1); room["to"] = ""; QVERIFY(!HistoryProtocol::validReceipt(room));
        auto anonymous = receiptNotice(p, 2, 1); anonymous["sender"] = ""; QVERIFY(!HistoryProtocol::validReceipt(anonymous));
    }
    void withReceiptNeverGoesBackwards() {
        auto p = message("Bob"); p["_receipt_untracked"] = true;
        const auto delivered = HistoryProtocol::withReceipt(p, receiptNotice(p, 2, 1));
        QCOMPARE(delivered.value("_receipt_state").toInt(), 2);
        QVERIFY(!delivered.contains("_receipt_untracked"));
        QCOMPARE(HistoryProtocol::withReceipt(delivered, receiptNotice(p, 1, 2)), delivered);
        QCOMPARE(HistoryProtocol::withReceipt(delivered, receiptNotice(p, 3, 1)), delivered);
        QCOMPARE(HistoryProtocol::withReceipt(delivered, receiptNotice(p, 3, 2)).value("_receipt_state").toInt(), 3);
        auto other = receiptNotice(p, 2, 1); other["to"] = "Carol"; QCOMPARE(HistoryProtocol::withReceipt(p, other), p);
        const auto room = message();
        QCOMPARE(HistoryProtocol::withReceipt(room, receiptNotice(p, 2, 1)), room);
        const auto gone = HistoryProtocol::tombstone(p);
        QCOMPARE(HistoryProtocol::withReceipt(gone, receiptNotice(p, 3, 9)), gone);
    }
    void tombstoneKeepsOnlyIdentityFields() {
        auto p = message("Bob");
        p["quote"] = "secret quote"; p["data"] = "AAAA"; p["local_path"] = "C:/video.mp4"; p["name"] = "demo.mp4";
        const auto t = HistoryProtocol::tombstone(p);
        for (const auto &key : {"type", "sender", "to", "_event_id", "_utc", "_recalled"}) QVERIFY2(t.contains(key), key);
        for (const auto &key : {"text", "quote", "data", "local_path", "name"}) QVERIFY2(!t.contains(key), key);
        QVERIFY(t.value("_recalled").toBool());
        QCOMPARE(t.size(), 6);
        QCOMPARE(HistoryProtocol::tombstone(t), t);
    }
    void stampIsIdempotentAndOnlyForMessages() {
        const QJsonObject users{{"type", "users"}};
        QCOMPARE(HistoryProtocol::stamp(users), users);
        const QJsonObject video{{"type", "video"}};
        QCOMPARE(HistoryProtocol::stamp(video), video);
        const auto stamped = HistoryProtocol::stamp({{"type", "chat"}, {"text", "x"}});
        QVERIFY(VideoProtocol::validId(stamped.value("_event_id").toString()));
        const auto time = QDateTime::fromString(stamped.value("_utc").toString(), Qt::ISODateWithMs);
        QVERIFY(time.isValid());
        QVERIFY(stamped.value("_utc").toString().endsWith('Z'));
        QCOMPARE(HistoryProtocol::stamp(stamped), stamped);
        const QString id = newId();
        QCOMPARE(HistoryProtocol::stamp({{"type", "chat"}, {"_event_id", id}}).value("_event_id").toString(), id);
    }

    void numberAcceptsOnlyWholeBoundedNumbers() {
        qint64 n = -7;
        QVERIFY(VideoProtocol::number(0, n)); QCOMPARE(n, qint64(0));
        QVERIFY(VideoProtocol::number(double(VideoProtocol::MaxSize), n)); QCOMPARE(n, VideoProtocol::MaxSize);
        n = -7;
        QVERIFY(!VideoProtocol::number(double(VideoProtocol::MaxSize) + 1, n));
        QVERIFY(!VideoProtocol::number(-1, n));
        QVERIFY(!VideoProtocol::number(1.5, n));
        QVERIFY(!VideoProtocol::number(QString("5"), n));
        QVERIFY(!VideoProtocol::number(QJsonValue(), n));
        QVERIFY(!VideoProtocol::number(true, n));
        QCOMPARE(n, qint64(-7));
        QVERIFY(VideoProtocol::number(3, n, 3));
        QVERIFY(!VideoProtocol::number(4, n, 3));
        QVERIFY(VideoProtocol::number(9007199254740991.0, n, 9007199254740991LL));
        QCOMPARE(n, 9007199254740991LL);
    }
    void identifiersAndGroupTargets() {
        const QString id = newId();
        QVERIFY(VideoProtocol::validId(id));
        QVERIFY(!VideoProtocol::validId(id.toUpper()));
        QVERIFY(!VideoProtocol::validId("{" + id + "}"));
        QVERIFY(!VideoProtocol::validId(QString("00000000-0000-0000-0000-000000000000")));
        QVERIFY(!VideoProtocol::validId(QString()));
        QVERIFY(VideoProtocol::groupTarget("group:" + id));
        QVERIFY(!VideoProtocol::groupTarget(id));
        QVERIFY(!VideoProtocol::groupTarget("group:"));
        QVERIFY(!VideoProtocol::groupTarget("group:not-a-uuid"));
        QVERIFY(!VideoProtocol::groupTarget("Bob"));
    }
    void videoFileNameRules() {
        QVERIFY(VideoProtocol::validName("clip.mp4"));
        QVERIFY(VideoProtocol::validName("CLIP.MP4"));
        QVERIFY(VideoProtocol::validName(QString(156, 'a') + ".mp4"));
        QVERIFY(!VideoProtocol::validName(QString(157, 'a') + ".mp4"));
        for (const QString &bad : {QString(), QString("clip.mkv"), QString("noextension"), QString("clip.mp4.exe"),
                                   QString("a/b.mp4"), QString("a\\b.mp4"), QString("a:b.mp4"), QString("../clip.mp4"),
                                   QString(" clip.mp4"), QString("clip.mp4 "), QString("a") + QChar(1) + ".mp4"})
            QVERIFY2(!VideoProtocol::validName(bad), qPrintable(bad));
    }
    void mp4SignatureNeedsTwelveBytes() {
        QVERIFY(VideoProtocol::isMp4(QByteArray::fromHex("000000186674797069736f6d")));
        QVERIFY(!VideoProtocol::isMp4(QByteArray::fromHex("000000186674797069736f")));
        QVERIFY(!VideoProtocol::isMp4(QByteArray("xxxxxxxxxxxx")));
        QVERIFY(!VideoProtocol::isMp4(QByteArray()));
    }
    void chunkDecodingIsStrict() {
        QByteArray bytes("keep");
        auto decode = [&](const QString &data) { return VideoProtocol::decode({{"data", data}}, bytes); };
        QVERIFY(decode(QString::fromLatin1(QByteArray("hello").toBase64()))); QCOMPARE(bytes, QByteArray("hello"));
        bytes = "keep";
        QVERIFY(!decode(QString()));
        QVERIFY(!decode("!!!!"));
        QVERIFY(!decode("aGVsbG8"));
        QVERIFY(!VideoProtocol::decode(QJsonObject(), bytes));
        QCOMPARE(bytes, QByteArray("keep"));
        QVERIFY(decode(QString::fromLatin1(QByteArray(int(VideoProtocol::ChunkSize), 'x').toBase64())));
        QCOMPARE(bytes.size(), int(VideoProtocol::ChunkSize));
        bytes = "keep";

        QVERIFY(!decode(QString::fromLatin1(QByteArray(int(VideoProtocol::ChunkSize) + 1, 'x').toBase64())));
    }
    void digestIsLowercaseSha256Hex() {
        QVERIFY(VideoProtocol::digest(QString(64, 'a')));
        QVERIFY(VideoProtocol::digest(QString(32, '0') + QString(32, 'f')));
        QVERIFY(!VideoProtocol::digest(QString(64, 'A')));
        QVERIFY(!VideoProtocol::digest(QString(63, 'a')));
        QVERIFY(!VideoProtocol::digest(QString(63, 'a') + 'g'));
    }

    void canonicalNamesIgnoreCaseSpacesAndUnicodeForm() {
        QCOMPARE(AuthProtocol::canonical("  Alice "), QString("alice"));
        QCOMPARE(AuthProtocol::canonical("ALICE"), AuthProtocol::canonical("alice"));
        const QString composed = QString("Th") + QChar(0x1EA3) + "o";
        const QString decomposed = QString("Tha") + QChar(0x0309) + "o";
        QVERIFY(composed != decomposed);
        QCOMPARE(AuthProtocol::canonical(composed), AuthProtocol::canonical(decomposed));
        QCOMPARE(AuthProtocol::canonical(QString(QChar(0x0110))), AuthProtocol::canonical(QString(QChar(0x0111))));
    }
    void nameValidation() {
        QVERIFY(AuthProtocol::validName("Alice"));
        QVERIFY(AuthProtocol::validName(QString(20, 'x')));
        QVERIFY(AuthProtocol::validName(" " + QString(20, 'x') + " "));
        QVERIFY(!AuthProtocol::validName(QString(21, 'x')));
        for (const QString &bad : {QString(), QString("   "), QString("A|B"), QString("A") + QChar(1), QString("A") + QChar(127)})
            QVERIFY2(!AuthProtocol::validName(bad), qPrintable(bad));
    }
    void recoveryCodeAndHashSizes() {
        QVERIFY(AuthProtocol::validRecovery(QString(64, 'a')));
        QVERIFY(AuthProtocol::validRecovery(QString(64, 'A')));
        QVERIFY(!AuthProtocol::validRecovery(QString(63, 'a')));
        QVERIFY(!AuthProtocol::validRecovery(QString(65, 'a')));
        QVERIFY(!AuthProtocol::validRecovery(QString(63, 'a') + 'g'));
        QByteArray a(32, 'x'), b = a; b[31] = 'y';
        QVERIFY(AuthProtocol::equalHash(a, a));
        QVERIFY(!AuthProtocol::equalHash(a, b));
        QVERIFY(!AuthProtocol::equalHash(a, QByteArray(31, 'x')));
        QVERIFY(!AuthProtocol::equalHash(QByteArray(), QByteArray()));
    }

    void groupImageLimitsAndPreview() {
        const QString small = jpegBase64(64, 48);
        QVERIFY(!small.isEmpty());
        QCOMPARE(GroupImageProtocol::decode(small).size(), QSize(64, 48));
        const auto preview = GroupImageProtocol::decode(small, 32);
        QVERIFY(!preview.isNull());
        QVERIFY(preview.width() <= 32 && preview.height() <= 32);
        QVERIFY(GroupImageProtocol::decode(QString()).isNull());
        QVERIFY(GroupImageProtocol::decode("!!!!").isNull());
        QVERIFY(GroupImageProtocol::decode(QString(131076, 'A')).isNull());
        QVERIFY(GroupImageProtocol::decode(jpegBase64(GroupImageProtocol::MaxSide + 1, 16)).isNull());
        QVERIFY(GroupImageProtocol::decode(jpegBase64(16, GroupImageProtocol::MaxSide + 1)).isNull());
        QVERIFY(!GroupImageProtocol::decode(jpegBase64(GroupImageProtocol::MaxSide, 16)).isNull());
        QImage image(8, 8, QImage::Format_RGB32); image.fill(Qt::red);
        QByteArray png; QBuffer buffer(&png); buffer.open(QIODevice::WriteOnly); image.save(&buffer, "PNG");
        QVERIFY(GroupImageProtocol::decode(QString::fromLatin1(png.toBase64())).isNull());
    }
};
QTEST_GUILESS_MAIN(ProtocolTests)
#include "protocol_tests.moc"
