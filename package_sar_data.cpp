#include "package_sar_data.h"
#include "AuxFileReader.h"
#include <cstring> // For memcpy
#include <QDebug>
#include <QImage>
#include <QDir>
#include <QBuffer>
#include <QImageReader>
#include <QImageWriter>

// 计算校验和的私有辅助函数
static uint8_t calculate_checksum(const uint8_t* data, size_t length) {
    uint8_t sum = 0;
    for (size_t i = 0; i < length; ++i) {
        sum += data[i];
    }
    return sum;
}

// 封装 SAR_DataInfo 的核心函数
SAR_DataInfo createSarDataInfo(const AuxHeader& auxHeader, uint32_t imageSize, uint16_t image_num) {
    SAR_DataInfo dataInfo;
    memset(&dataInfo, 0, sizeof(SAR_DataInfo));

    // 帧头 (0d): 固定值 0x55AA
    dataInfo.frame_header = 0x55AA;

    // 数据长度 (2d): 消息长度，从该字段开始到消息内容结束，包含帧头和校验和
    // SAR_DataInfo 的总大小是 170字节，所以数据长度 = 170 + 图像大小
    dataInfo.data_length = sizeof(SAR_DataInfo) + imageSize;

    // 消息地址字, 类型, 计数, 源/目的地址, 指令类型/计数 (6d - 17d):
    // 协议未明确说明如何获取，此处使用占位符
    dataInfo.message_addr = 0x0001;
    dataInfo.message_type = 0x0001;
    dataInfo.message_count = image_num;
    dataInfo.source_addr = 0;
    dataInfo.dest_addr = 0;
    dataInfo.cmd_type = 0;
    dataInfo.cmd_count = 0;

    // 图像行数 (18d): 来自 AuxHeader 的 pulse_num
    dataInfo.image_rows = static_cast<uint16_t>(auxHeader.pulse_num);
    // 图像列数 (20d): 来自 AuxHeader 的 pulse_len
    dataInfo.image_cols = static_cast<uint16_t>(auxHeader.pulse_len);

    // 图像可用标志 (22d): 协议指定可用为 FFFFH
    dataInfo.image_available_flag = 0xFFFF;

    // 惯导数据：从 double 转换为 Int16/Int32 并进行量化
    // 注意：你提供的 AuxFileReader 代码中没有具体的惯导数据向量，我将使用 m_header 中的参考值作为示例
    // 实际使用时，你可能需要传入相关的惯导数据数组并取其中位数或特定值

    // 滚动角 (24d): 来自 auxHeader.roll_ref，量化当量 5.49334e-3°
    dataInfo.roll_angle = static_cast<int16_t>(round(auxHeader.roll_ref / 5.49334e-3));
    // 航向角 (26d): 来自 auxHeader.yaw_ref，量化当量 5.49334e-3°
    dataInfo.heading_angle = static_cast<int16_t>(round(auxHeader.yaw_ref / 5.49334e-3));
    // 俯仰角 (28d): 来自 auxHeader.pitch_ref，量化当量 5.49334e-3°
    dataInfo.pitch_angle = static_cast<int16_t>(round(auxHeader.pitch_ref / 5.49334e-3));
    // 导航经度 (30d): 来自 auxHeader.lng_s，量化当量 8.38191e-8°
    dataInfo.nav_lng = static_cast<int32_t>(round(auxHeader.lng_s / 8.38191e-8));
    // 导航纬度 (34d): 来自 auxHeader.lat_s，量化当量 8.38191e-8°
    dataInfo.nav_lat = static_cast<int32_t>(round(auxHeader.lat_s / 8.38191e-8));
    // 导航高度 (38d): 来自 auxHeader.alt_path，量化当量 9.3133e-6°
    dataInfo.nav_alt = static_cast<int16_t>(round(auxHeader.alt_path / 9.3133e-6));

    // 速度 (40d - 44d): AuxFileReader 中没有，此处使用占位符 0
    dataInfo.north_vel = 0;
    dataInfo.up_vel = 0;
    dataInfo.east_vel = 0;

    // 时间 (46d - 49d): AuxFileReader 中没有，此处使用占位符 0
    dataInfo.img_time_h = 0;
    dataInfo.img_time_m = 0;
    dataInfo.img_time_s = 0;
    dataInfo.img_time_ms = 0;

    // 图像点经纬度、高度、斜距 (98d - 156d): AuxFileReader 中没有，此处使用占位符 0
    dataInfo.top_left_alt = 0;
    dataInfo.bottom_left_alt = 0;
    dataInfo.bottom_right_alt = 0;
    dataInfo.top_right_alt = 0;
    dataInfo.center_alt = 0;
    dataInfo.top_left_lng = static_cast<int32_t>(round(auxHeader.lng11 / 8.38191e-8));
    dataInfo.bottom_left_lng = static_cast<int32_t>(round(auxHeader.lngM1 / 8.38191e-8));
    dataInfo.bottom_right_lng = static_cast<int32_t>(round(auxHeader.lngMN / 8.38191e-8));
    dataInfo.top_right_lng = static_cast<int32_t>(round(auxHeader.lng1N / 8.38191e-8));
    dataInfo.center_lng = 0;
    dataInfo.top_left_lat = static_cast<int32_t>(round(auxHeader.lat11 / 8.38191e-8));
    dataInfo.bottom_left_lat = static_cast<int32_t>(round(auxHeader.latM1 / 8.38191e-8));
    dataInfo.bottom_right_lat = static_cast<int32_t>(round(auxHeader.latMN / 8.38191e-8));
    dataInfo.top_right_lat = static_cast<int32_t>(round(auxHeader.lat1N / 8.38191e-8));
    dataInfo.center_lat = 0;
    dataInfo.top_left_range = 0;
    dataInfo.bottom_left_range = 0;
    dataInfo.bottom_right_range = 0;
    dataInfo.top_right_range = 0;
    dataInfo.center_range = 0;

    // 像素间隙距离 (159d): 此处暂定距离像分辨率，即Rbin
    dataInfo.pixel_gap = static_cast<int8_t>(round(auxHeader.Rbin / 0.01));

    // SAR成像下视角 (160d): AuxFileReader 中没有，此处使用占位符 0
    dataInfo.depression_angle = 0;

    // SAR成像斜视角 (162d): AuxFileReader 中没有，此处使用占位符 0
    dataInfo.squint_angle = 0;

    // 侧视方向 (164d): 协议指定 0x00 为左侧视，此处假设为左侧视
    dataInfo.side_look_dir = 0x00;

    // 校验和字段先置零
    dataInfo.checksum = 0;

    // 计算并填充校验和
    // 校验和从第三字节开始（消息地址字）到校验和字段前一位
    // 即从地址 2d 到 168d，对应字节索引 2 到 168
    uint8_t* ptr = reinterpret_cast<uint8_t*>(&dataInfo);
    dataInfo.checksum = calculate_checksum(ptr + sizeof(uint16_t), sizeof(SAR_DataInfo) - sizeof(uint16_t) - sizeof(uint8_t));

    return dataInfo;
}

// =================== 新增离线打包函数 ===================
bool createBinFileFromTifAndAux(const QString& tifFilePath, const QString& auxFilePath, const QString& outputBinFilePath, uint16_t image_num)
{
    // 1. 读取AUX文件
    AuxFileReader auxReader;
    if (!auxReader.read(auxFilePath)) {
        qWarning() << "Failed to read AUX file:" << auxFilePath;
        return false;
    }

    // 2. 使用QImageReader来安全地读取TIF文件并转换为JPG数据
    QImageReader reader(tifFilePath);
    if (!reader.canRead()) {
        qWarning() << "QImageReader cannot read file:" << tifFilePath;
        return false;
    }

    const int newMemoryLimitMB = 2048;
    qDebug() << "Setting QImageReader allocation limit to" << newMemoryLimitMB << "MB.";
    reader.setAllocationLimit(newMemoryLimitMB);

    QImage tifImage = reader.read();
    if (tifImage.isNull()) {
        qWarning() << "Failed to load TIF image into QImage. Potential reasons: file corrupted or still too large.";
        qWarning() << "Reader error:" << reader.errorString();
        return false;
    }

    // 将读取的QImage数据保存为JPG格式到QByteArray
    QByteArray jpgData;
    QBuffer buffer(&jpgData);
    buffer.open(QIODevice::WriteOnly);

    QImageWriter writer(&buffer, "JPG");
    writer.setQuality(80); // 设置JPG质量
    if (!writer.write(tifImage)) {
        qWarning() << "Failed to save QImage to JPG buffer.";
        return false;
    }

    // 3. 准备SAR_DataInfo
    SAR_DataInfo dataInfo = createSarDataInfo(auxReader.getHeader(), jpgData.size(), image_num);

    // 4. 将 SAR_DataInfo 和 JPG 数据组合成完整数据包
    QByteArray fullMessage;
    fullMessage.append(reinterpret_cast<const char*>(&dataInfo), sizeof(SAR_DataInfo));
    fullMessage.append(jpgData);

    // 5. 将完整数据包拆分为帧并写入bin文件
    QFile binFile(outputBinFilePath);
    if (!binFile.open(QIODevice::WriteOnly)) {
        qWarning() << "Failed to open bin file for writing:" << outputBinFilePath;
        return false;
    }

    qint64 totalPackets = (fullMessage.size() + 4096 - 1) / 4096;
    qint64 currentOffset = 0;

    for (int i = 0; i < totalPackets; ++i) {
        SAR_Frame header;
        memset(&header, 0, sizeof(SAR_Frame));

        qint64 payloadSize = qMin(static_cast<qint64>(4096), fullMessage.size() - currentOffset);
        QByteArray payload = fullMessage.mid(currentOffset, payloadSize);

        header.fixed_value = 0x90E9;
        header.image_number =image_num;
        header.image_size = jpgData.size();
        header.current_packet = i + 1;
        header.total_packets = totalPackets;
        header.data_length = payloadSize;
        header.checksum = calculate_checksum(reinterpret_cast<const uint8_t*>(payload.constData()), payload.size());

        binFile.write(reinterpret_cast<const char*>(&header), sizeof(SAR_Frame));
        binFile.write(payload);

        currentOffset += payloadSize;
    }

    binFile.close();
    qDebug() << "Successfully created bin file at:" << outputBinFilePath;
    return true;
}

// =================== SarPacketizer 类的新实现 ===================
SarPacketizer::SarPacketizer(const QString& binFilePath)
{
    m_binFile.setFileName(binFilePath);
    if (!m_binFile.open(QIODevice::ReadOnly)) {
        qWarning() << "Failed to open bin file for reading:" << binFilePath;
    }
}

SarPacketizer::~SarPacketizer()
{
    if (m_binFile.isOpen()) {
        m_binFile.close();
    }
}

// 检查是否还有下一个数据包
bool SarPacketizer::hasNextPacket()
{
    return m_binFile.isOpen() && !m_binFile.atEnd();
}

// 获取下一个数据包
QByteArray SarPacketizer::getNextPacket()
{
    if (!hasNextPacket()) {
        return QByteArray();
    }

    // 读取帧头以获取数据长度
    QByteArray headerData = m_binFile.read(sizeof(SAR_Frame));
    if (headerData.size() != sizeof(SAR_Frame)) {
        qWarning() << "Failed to read full frame header from bin file.";
        return QByteArray();
    }

    const SAR_Frame* header = reinterpret_cast<const SAR_Frame*>(headerData.constData());
    qint64 payloadSize = header->data_length;

    // 读取有效载荷
    QByteArray payloadData = m_binFile.read(payloadSize);
    if (payloadData.size() != payloadSize) {
        qWarning() << "Failed to read full payload from bin file.";
        return QByteArray();
    }

    // 组合成完整的包
    QByteArray fullPacket = headerData;
    fullPacket.append(payloadData);

    return fullPacket;
}

// 核心解包函数实现
/**
 * @brief Unpackages SAR data from a binary file into an image file.
 * @param input_filename Path to the input binary file.
 * @param output_image_filename Path to save the output image file.
 * @return true if successful, false otherwise.
 */
bool unpackage_sar_data(const QString& input_filename, const QString& output_image_filename) {
    std::string input_path = input_filename.toLocal8Bit().toStdString();

    std::ifstream file(input_path, std::ios::binary);
    if (!file) {
        qCritical() << "Error: Cannot open file" << input_filename;
        return false;
    }

    std::vector<uint8_t> full_message;
    uint16_t total_packets = 0;

    for (;;) {
        SAR_Frame frame_header;
        file.read(reinterpret_cast<char*>(&frame_header), sizeof(SAR_Frame));

        if (file.eof()) {
            break;
        }

        if (file.gcount() != sizeof(SAR_Frame)) {
            qCritical() << "Error: Failed to read frame header or file is corrupted.";
            return false;
        }

        if (frame_header.fixed_value != 0x90E9) {
            qCritical() << "Error: Frame header fixed value mismatch, file may be corrupted.";
            return false;
        }

        if (total_packets == 0) {
            total_packets = frame_header.total_packets;
            qDebug() << "Total packets:" << total_packets;
            qDebug() << "Image size:" << frame_header.image_size << "bytes";
        }

        std::vector<uint8_t> packet_data(frame_header.data_length);
        file.read(reinterpret_cast<char*>(packet_data.data()), frame_header.data_length);
        if (file.gcount() != frame_header.data_length) {
            qCritical() << "Error: Failed to read data packet.";
            return false;
        }

        uint8_t calculated_checksum = calculate_checksum(packet_data.data(), packet_data.size());
        if (calculated_checksum != frame_header.checksum) {
            qCritical() << "Error: Checksum mismatch in packet" << frame_header.current_packet << ".";
            return false;
        }

        full_message.insert(full_message.end(), packet_data.begin(), packet_data.end());
        qDebug() << "Successfully unpacked packet" << frame_header.current_packet << "/" << frame_header.total_packets << ", data length:" << frame_header.data_length << "bytes";
    }

    size_t data_info_fixed_size = sizeof(SAR_DataInfo);
    if (full_message.size() < data_info_fixed_size) {
        qCritical() << "Error: Full message length is insufficient, cannot parse SAR_DataInfo.";
        return false;
    }
    uint8_t internal_checksum = calculate_checksum(full_message.data() + 2, data_info_fixed_size - 2 - sizeof(uint8_t));
    if (full_message[data_info_fixed_size - sizeof(uint8_t)] != internal_checksum) {
        qCritical() << "Error: SAR_DataInfo internal checksum mismatch.";
        return false;
    }

    SAR_DataInfo data_info;
    memcpy(&data_info, full_message.data(), data_info_fixed_size);

    qDebug() << "\n--- SAR_DataInfo Parsed Result ---";
    qDebug() << "Frame header: 0x" << QString::number(data_info.frame_header, 16);
    qDebug() << "Message length:" << data_info.data_length << "bytes";
    qDebug() << "Message address:" << data_info.message_addr;
    qDebug() << "Message type:" << data_info.message_type;
    qDebug() << "Message count:" << data_info.message_count;
    qDebug() << "Source address:" << data_info.source_addr;
    qDebug() << "Destination address:" << data_info.dest_addr;
    qDebug() << "Command type:" << static_cast<int>(data_info.cmd_type);
    qDebug() << "Command count:" << static_cast<int>(data_info.cmd_count);
    qDebug() << "Image rows:" << data_info.image_rows;
    qDebug() << "Image cols:" << data_info.image_cols;
    qDebug() << "Image available flag: 0x" << QString::number(data_info.image_available_flag, 16);
    qDebug() << "IMU - Roll angle:" << data_info.roll_angle;
    qDebug() << "IMU - Heading angle:" << data_info.heading_angle;
    qDebug() << "IMU - Pitch angle:" << data_info.pitch_angle;
    qDebug() << "Navigation longitude:" << data_info.nav_lng;
    qDebug() << "Navigation latitude:" << data_info.nav_lat;
    qDebug() << "Navigation altitude:" << data_info.nav_alt;
    qDebug() << "North velocity:" << data_info.north_vel;
    qDebug() << "Up velocity:" << data_info.up_vel;
    qDebug() << "East velocity:" << data_info.east_vel;
    qDebug() << "Imaging time:" << static_cast<int>(data_info.img_time_h) << ":" << static_cast<int>(data_info.img_time_m) << ":" << static_cast<int>(data_info.img_time_s) << "." << static_cast<int>(data_info.img_time_ms);
    qDebug() << "Pixel gap:" << static_cast<int>(data_info.pixel_gap);
    qDebug() << "Checksum: 0x" << QString::number(static_cast<int>(data_info.checksum), 16);

    // Save data to a .txt file
    QFileInfo inputInfo(input_filename);
    QString baseName = inputInfo.baseName();
    QString outputDir = QFileInfo(output_image_filename).path();
    QString dataTxtPath = outputDir + QDir::separator() + baseName + "_info.txt";
    QFile dataTxtFile(dataTxtPath);

    if (!dataTxtFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qWarning() << "Failed to open info file for writing:" << dataTxtPath;
    } else {
        QTextStream out(&dataTxtFile);
        out << "--- SAR_DataInfo Parsed Result ---\n";
        out << "Frame header: 0x" << QString::number(data_info.frame_header, 16) << "\n";
        out << "Message length: " << data_info.data_length << " bytes\n";
        out << "Message address: " << data_info.message_addr << "\n";
        out << "Message type: " << data_info.message_type << "\n";
        out << "Message count: " << data_info.message_count << "\n";
        out << "Source address: " << data_info.source_addr << "\n";
        out << "Destination address: " << data_info.dest_addr << "\n";
        out << "Command type: " << static_cast<int>(data_info.cmd_type) << "\n";
        out << "Command count: " << static_cast<int>(data_info.cmd_count) << "\n";
        out << "Image rows: " << data_info.image_rows << "\n";
        out << "Image cols: " << data_info.image_cols << "\n";
        out << "Image available flag: 0x" << QString::number(data_info.image_available_flag, 16) << "\n";
        out << "IMU - Roll angle: " << data_info.roll_angle << "\n";
        out << "IMU - Heading angle: " << data_info.heading_angle << "\n";
        out << "IMU - Pitch angle: " << data_info.pitch_angle << "\n";
        out << "Navigation longitude: " << data_info.nav_lng << "\n";
        out << "Navigation latitude: " << data_info.nav_lat << "\n";
        out << "Navigation altitude: " << data_info.nav_alt << "\n";
        out << "North velocity: " << data_info.north_vel << "\n";
        out << "Up velocity: " << data_info.up_vel << "\n";
        out << "East velocity: " << data_info.east_vel << "\n";
        out << "Imaging time: " << static_cast<int>(data_info.img_time_h) << ":" << static_cast<int>(data_info.img_time_m) << ":" << static_cast<int>(data_info.img_time_s) << "." << static_cast<int>(data_info.img_time_ms) << "\n";
        out << "Pixel gap: " << static_cast<int>(data_info.pixel_gap) << "\n";
        out << "Checksum: 0x" << QString::number(static_cast<int>(data_info.checksum), 16) << "\n";
    }

    // --- Based on message_type, process the data ---
    if (data_info.message_type == 0x0003) {
        // GMTI Data Processing
        qDebug() << "\n--- Processing GMTI Data ---";

        size_t gmti_info_size = sizeof(GmtInfo);
        size_t png_data_size = full_message.size() - data_info_fixed_size - gmti_info_size;

        if (full_message.size() < data_info_fixed_size + gmti_info_size) {
            qCritical() << "Error: Full message size is too small to contain GMTI data.";
            return false;
        }

        std::vector<uint8_t> gmti_original_data(full_message.begin() + data_info_fixed_size, full_message.begin() + data_info_fixed_size + gmti_info_size);
        std::vector<uint8_t> png_data(full_message.begin() + data_info_fixed_size + gmti_info_size, full_message.end());

        qDebug() << "Unpacked GMTI data size:" << gmti_original_data.size() << "bytes";
        qDebug() << "Unpacked PNG image size:" << png_data.size() << "bytes";

        // Parse and append GMTI data to the .txt file
        parseAndLogGmtDataToFile(gmti_original_data, dataTxtFile);

        // Save GMTI original data and PNG image
        QString gmtiBinPath = outputDir + QDir::separator() + baseName + "_gmti_parsed.bin";
        QString pngPath = outputDir + QDir::separator() + baseName + "_gmti_image.png";

        saveDataToFile(gmtiBinPath, gmti_original_data);
        saveDataToFile(pngPath, png_data);

        qDebug() << "GMTI data saved to" << gmtiBinPath;
        qDebug() << "GMTI image saved to" << pngPath;
    } else {
        // SAR/ISAR Data Processing (original logic)
        qDebug() << "\n--- Processing SAR/ISAR Data ---";
        std::vector<uint8_t> image_data(full_message.begin() + data_info_fixed_size, full_message.end());
        qDebug() << "Unpacked image data size:" << image_data.size() << "bytes";

        std::string output_path = output_image_filename.toLocal8Bit().toStdString();
        saveDataToFile(QString::fromStdString(output_path), image_data);
        qDebug() << "Image data saved to" << output_image_filename;
    }

    return true;
}

// Helper function to save binary data to a file
void saveDataToFile(const QString& filePath, const std::vector<uint8_t>& data) {
    std::string path = filePath.toLocal8Bit().toStdString();
    std::ofstream file(path, std::ios::binary);
    if (file) {
        file.write(reinterpret_cast<const char*>(data.data()), data.size());
    } else {
        qCritical() << "Failed to save file:" << filePath;
    }
}

// Helper function to parse GMTI data and append it to a QIODevice
void parseAndLogGmtDataToFile(const std::vector<uint8_t>& gmtiData, QIODevice& device) {
    if (gmtiData.size() < sizeof(GmtInfo)) {
        qWarning() << "GMTI data size is too small to parse.";
        return;
    }

    QTextStream out(&device);
    const GmtInfo* gmtiInfo = reinterpret_cast<const GmtInfo*>(gmtiData.data());

    out << "\n--- GMTI Original Data Parsed ---\n";
    out << "Target Count: " << gmtiInfo->target_count << "\n";
    out << "IMU Time: " << static_cast<double>(gmtiInfo->imu_time) * 0.001 << " s\n";
    out << "Base Image Number: " << gmtiInfo->image_number << "\n";

    if (gmtiInfo->target_count > 40) {
        qWarning() << "Warning: Target count exceeds protocol limit (40). Only parsing up to 40 targets.";
    }

    for (int i = 0; i < qMin(static_cast<int>(gmtiInfo->target_count), 40); ++i) {
        const TargetInfo* target = reinterpret_cast<const TargetInfo*>(gmtiInfo->targets + i * sizeof(TargetInfo));
        const double QUANTIZER = 8.38191e-8;
        const double VEL_QUANTIZER = 0.01;
        const double ANGLE_QUANTIZER = 0.01;

        double lng = static_cast<double>(target->lng) * QUANTIZER;
        double lat = static_cast<double>(target->lat) * QUANTIZER;
        double radial_vel = static_cast<double>(target->radial_velocity) * VEL_QUANTIZER;
        double heading_dir = static_cast<double>(target->heading_direction) * ANGLE_QUANTIZER;

        out << "--- Target " << target->target_id << " ---\n";
        out << "  Longitude: " << lng << "°\n";
        out << "  Latitude: " << lat << "°\n";
        out << "  Pixel Offset X: " << target->pixel_offset_x << "\n";
        out << "  Pixel Offset Y: " << target->pixel_offset_y << "\n";
        out << "  Radial Velocity: " << radial_vel << " m/s\n";
        out << "  Heading Direction: " << heading_dir << "°\n";
    }
}
