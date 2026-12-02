#Kết quả bản kiểm thử giao thức (Protocol)

Build thành công Server, ChatClient và các target kiểm thử trên Windows 11 / Qt 6.12.0 MinGW 64-bit, Release, BUILD_TESTING=ON.

Kiểm thử bản này:

Bổ sung target protocol_tests (tests/protocol_tests.cpp) vào CMake/CTest, chạy 17 bài kiểm thử đơn vị (PASS) bao phủ trực tiếp 4 lớp giao thức ở tầng Shared mà không cần mở socket hay database.

HistoryProtocol: phân loại tin nhắn và loại cho phép chỉnh sửa; kiểm tra validEdit (giới hạn 4.000 ký tự, từ chối chuỗi trắng, ký tự NUL, revision lẻ/chuỗi, sai định dạng event_id); đảm bảo withEdit chỉ áp dụng revision mới hơn, khớp người gửi (không phân biệt hoa/thường), đúng to/kind và không ghi đè tin media hoặc tombstone; kiểm tra validReceipt (state 1..3, revision >= 1, từ chối phòng chung/thiếu sender) và withReceipt không lùi trạng thái, xóa _receipt_untracked; xác minh tombstone chỉ giữ đúng 6 trường định danh, xóa sạch nội dung nhạy cảm và lũy đẳng; kiểm tra stamp chỉ gắn _event_id (UUID) và _utc (ISO-8601 Z) cho gói tin nhắn.

VideoProtocol: kiểm tra number chấp nhận số nguyên không âm trong giới hạn MaxSize/ngưỡng tùy chỉnh và từ chối số âm, số thực lẻ, chuỗi, boolean; kiểm tra UUID chữ thường và định dạng group:<uuid>; xác minh validName chỉ nhận đuôi .mp4/.MP4 tối đa 160 ký tự, chặn ký tự điều khiển, khoảng trắng đầu/cuối và ký tự đường dẫn; kiểm tra header MP4 12 byte (isMp4), giải mã Base64 từng chunk tối đa ChunkSize không làm hỏng buffer khi lỗi, và định dạng SHA-256 hex 64 ký tự chữ thường.

AuthProtocol: kiểm tra canonical cắt khoảng trắng, hạ chữ thường và chuẩn hóa tổ hợp Unicode (NFC/NFD, tiếng Việt có dấu, Đ/đ); kiểm tra validName (1–20 ký tự sau trim, chặn rỗng, |, ký tự điều khiển); kiểm tra mã khôi phục 64 ký tự hex và so sánh mã băm 32 byte (equalHash).

GroupImageProtocol: kiểm tra giải mã ảnh JPEG Base64 và tạo ảnh thu nhỏ xem trước đúng tỷ lệ; từ chối chuỗi rỗng, Base64 lỗi, dữ liệu vượt ngưỡng kích thước, ảnh vượt MaxSide và định dạng không phải JPEG (như PNG).

Chạy CTest cho protocol_tests với QT_QPA_PLATFORM=offscreen: 1/1 bộ qua, 0 lỗi. Xem Logs/protocol-*.txt.

Server, Client và các bộ kiểm thử cũ không thay đổi; không đổi schema SQLite, dữ liệu tài khoản hoặc định dạng gói tin mạng.

Không chạy lại các bộ mạng/TLS, giao diện hay bài đúng 1 GiB trong đợt này. Các báo cáo 
