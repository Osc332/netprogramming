#pragma once

#ifndef SERIALIZED_DATA_HPP
#define SERIALIZED_DATA_HPP

// Чтобы std::min/std::max не ломались макросами из <windows.h>,
// даже если этот заголовок подключён первым.
#if defined(_WIN32) || defined(WIN32)
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#endif

#include <network_common.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace net_detail
{
    inline void SendAll(socket_t sock, const char* data, size_t size)
    {
        size_t sent = 0;
        while (sent < size)
        {
            const size_t maxChunk = (std::numeric_limits<netsize_t>::max)();
            const size_t chunk = (std::min)(size - sent, maxChunk);

            const ssize_t bytes = send(sock, data + sent, static_cast<netsize_t>(chunk), 0);
            if (bytes <= 0)
            {
                throw std::runtime_error("send failed");
            }

            sent += static_cast<size_t>(bytes);
        }
    }

    inline void RecvAll(socket_t sock, char* data, size_t size)
    {
        size_t received = 0;
        while (received < size)
        {
            const size_t maxChunk = (std::numeric_limits<netsize_t>::max)();
            const size_t chunk = (std::min)(size - received, maxChunk);

            const ssize_t bytes = recv(sock, data + received, static_cast<netsize_t>(chunk), 0);
            if (bytes <= 0)
            {
                throw std::runtime_error("recv failed");
            }

            received += static_cast<size_t>(bytes);
        }
    }

    inline void WriteU64BE(char* out, std::uint64_t value)
    {
        for (int i = 7; i >= 0; --i)
        {
            out[i] = static_cast<char>(value & 0xFFu);
            value >>= 8;
        }
    }

    inline std::uint64_t ReadU64BE(const char* in)
    {
        std::uint64_t value = 0;
        for (int i = 0; i < 8; ++i)
        {
            value = (value << 8) | static_cast<unsigned char>(in[i]);
        }
        return value;
    }
} // namespace net_detail

class Data
{
public:
    explicit Data(std::string line)
        : line_(std::move(line))
    {
    }

    const std::string& GetLine() const
    {
        return line_;
    }

    void SendTo(socket_t sock)
    {
        std::array<char, 8> prefix{};
        net_detail::WriteU64BE(prefix.data(), static_cast<std::uint64_t>(line_.size()));

        net_detail::SendAll(sock, prefix.data(), prefix.size());
        net_detail::SendAll(sock, line_.data(), line_.size());
    }

    static Data ReceiveFrom(socket_t sock)
    {
        std::array<char, 8> prefix{};
        net_detail::RecvAll(sock, prefix.data(), prefix.size());

        const std::uint64_t size64 = net_detail::ReadU64BE(prefix.data());
        constexpr std::uint64_t MaxMessageSize = 16u * 1024u * 1024u;

        if (size64 > MaxMessageSize)
        {
            throw std::runtime_error("message too large");
        }

        std::string line(static_cast<size_t>(size64), '\0');
        if (!line.empty())
        {
            net_detail::RecvAll(sock, line.data(), line.size());
        }

        return Data(std::move(line));
    }

    friend std::ostream& operator<<(std::ostream& s, const Data& data)
    {
        return s << data.line_;
    }

private:
    std::string line_;
};

struct SupportRequest
{
    std::string applicant_name;
    std::string problem_description;
    int priority = 0;
    double resolution_hours = 0.0;

    std::string Serialize() const
    {
        std::ostringstream hours;
        hours.imbue(std::locale::classic());
        hours << std::setprecision(std::numeric_limits<double>::max_digits10)
            << resolution_hours;

        std::string out;
        AppendField(out, applicant_name);
        AppendField(out, problem_description);
        AppendField(out, std::to_string(priority));
        AppendField(out, hours.str());

        return out;
    }

    static SupportRequest Deserialize(const std::string& payload)
    {
        SupportRequest request;

        size_t pos = 0;
        request.applicant_name = ReadField(payload, pos);
        request.problem_description = ReadField(payload, pos);

        const std::string priorityText = ReadField(payload, pos);
        const std::string hoursText = ReadField(payload, pos);

        if (pos != payload.size())
        {
            throw std::runtime_error("invalid request: trailing data");
        }

        try
        {
            size_t used = 0;
            request.priority = std::stoi(priorityText, &used);
            if (used != priorityText.size())
            {
                throw std::invalid_argument("priority");
            }

            used = 0;
            request.resolution_hours = std::stod(hoursText, &used);
            if (used != hoursText.size())
            {
                throw std::invalid_argument("hours");
            }
        }
        catch (const std::exception&)
        {
            throw std::runtime_error("invalid request: bad numeric field");
        }

        if (request.priority < 1 || request.priority > 5)
        {
            throw std::runtime_error("invalid request: priority out of range");
        }

        if (!std::isfinite(request.resolution_hours) ||
            request.resolution_hours <= 0.0)
        {
            throw std::runtime_error("invalid request: bad resolution time");
        }

        return request;
    }

    friend std::ostream& operator<<(std::ostream& os, const SupportRequest& request)
    {
        os << "Applicant: " << request.applicant_name << '\n'
            << "Problem: " << request.problem_description << '\n'
            << "Priority: " << request.priority << '\n'
            << "Resolution time: " << request.resolution_hours << " h";
        return os;
    }

private:
    static void AppendField(std::string& out, const std::string& value)
    {
        out += std::to_string(value.size());
        out.push_back(':');
        out += value;
    }

    static std::string ReadField(const std::string& in, size_t& pos)
    {
        const size_t colon = in.find(':', pos);
        if (colon == std::string::npos)
        {
            throw std::runtime_error("invalid request: missing field length");
        }

        const std::string lengthText = in.substr(pos, colon - pos);
        if (lengthText.empty())
        {
            throw std::runtime_error("invalid request: empty field length");
        }

        unsigned long long length64 = 0;
        try
        {
            size_t used = 0;
            length64 = std::stoull(lengthText, &used);
            if (used != lengthText.size())
            {
                throw std::invalid_argument("length");
            }
        }
        catch (const std::exception&)
        {
            throw std::runtime_error("invalid request: bad field length");
        }

        const size_t dataStart = colon + 1;
        if (length64 > static_cast<unsigned long long>(in.size() - dataStart))
        {
            throw std::runtime_error("invalid request: field length too large");
        }

        const size_t length = static_cast<size_t>(length64);
        pos = dataStart + length;

        return in.substr(dataStart, length);
    }
};

#endif // SERIALIZED_DATA_HPP