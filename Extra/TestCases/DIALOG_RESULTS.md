#Kết quả bản kiểm thử hộp thoại (Dialog)

Build thành công Server, ChatClient và các target kiểm thử trên Windows 11 / Qt 6.12.0 MinGW 64-bit, Release, BUILD_TESTING=ON.

Kiểm thử bản này:

dialog_tests (tests/dialog_tests.cpp): 8 mục PASS (gồm initTestCase khởi tạo QSettings cô lập trong thư mục tạm), 0 FAIL, kiểm tra giao diện và luồng xác thực của 3 hộp thoại phía Client (ConnectionDialog, PasswordDialog, RecoveryDialog).

ConnectionDialog — ma trận chế độ tài khoản: xác minh 5 chế độ (đăng nhập, đăng ký, đặt lại mật khẩu bằng mã khôi phục, đặt lại qua email, liên kết email cho tài khoản cũ) chỉ hiển thị đúng các trường cần thiết (confirmPasswordInput, emailInput, recoveryCodeInput).

ConnectionDialog — kiểm tra dữ liệu đầu vào từng chế độ: chặn mật khẩu ngoài ngưỡng 8–128 ký tự, mật khẩu xác nhận không khớp, mã khôi phục khác 64 ký tự và định dạng email không hợp lệ trước khi đóng hộp thoại.

ConnectionDialog — cấu hình xuất ra (ConnectionProfile): đảm bảo hồ sơ truyền cho SessionConnection chỉ bật đúng cờ hành động đã chọn (registerAccount, resetPassword, emailReset, emailBind) và chuẩn hóa email (cắt khoảng trắng, hạ chữ thường).

ConnectionDialog — bảo mật khi chuyển chế độ: xóa trắng toàn bộ mật khẩu, xác nhận và mã khôi phục đã nhập khi đổi authMode, đặt lại trạng thái ẩn mật khẩu (QLineEdit::Password) và cập nhật gợi ý nhập mật khẩu mới ở các chế độ đặt lại.

PasswordDialog: từ chối gửi yêu cầu mạng khi chưa đăng nhập hoặc đang truyền video (giữ nguyên dữ liệu để người dùng gửi lại), chặn mật khẩu mới trùng mật khẩu cũ hoặc ngắn dưới 8 ký tự.

RecoveryDialog: ô hiển thị mã khôi phục mặc định ẩn và chỉ đọc; khôi phục trạng thái nút/ô nhập khi yêu cầu thất bại; hiển thị mã 64 ký tự và xóa sạch mật khẩu hiện tại ngay khi nhận tín hiệu tạo mã thành công.

Chạy CTest cho dialog_tests với QT_QPA_PLATFORM=offscreen: 1/1 bộ qua, 0 lỗi. Xem Logs/dialog-*.txt.

Server, Shared và giao thức mạng không thay đổi; không đổi schema SQLite, dữ liệu tài khoản hoặc định dạng lưu trữ QSettings thực tế (kiểm thử dùng IniFormat trong thư mục tạm riêng biệt).

Không chạy lại các bộ mạng/TLS, lưu trữ hay bài đúng 1 GiB trong đợt này; chưa kiểm thử trực tiếp hai máy LAN.
