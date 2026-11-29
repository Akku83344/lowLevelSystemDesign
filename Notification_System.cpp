/*
===============================================================================
LLD PRACTICE: NOTIFICATION SYSTEM
Language: C++17 | SDE-1 Low-Level Design practice

PROBLEM
-------
Send a message to a user through Email, SMS and/or Push. Respect the user's
channel preferences, retry failed sends, and track the notification status.

REQUIREMENTS
------------
1. Support EMAIL, SMS and PUSH.
2. Caller provides a user and message.
3. Send only through channels enabled by the user.
4. A notification may use multiple enabled channels.
5. Retry a failed channel up to 3 total attempts.
6. Status: PENDING initially, SENT if at least one channel succeeds,
   otherwise FAILED.
7. Keep the design extensible.

ASSUMPTIONS
-----------
- Internal caller; no UI.
- User already has email, phone and device token.
- Senders are mocked and print their result.
- Synchronous execution; no concurrency.
- No templates, priorities, scheduling or rate limiting.

CLASSES AND RESPONSIBILITIES
----------------------------
1. User                  - contact details and enabled channels; isEnabled()
2. Notification          - id, user, message and status
3. NotificationChannel   - interface: send() and getType()
4. EmailChannel          - mock email sender
5. SmsChannel            - mock SMS sender; fails twice to demonstrate retry
6. PushChannel           - mock push sender
7. ChannelFactory        - creates a channel for a ChannelType
8. NotificationService   - checks preferences, retries and sets final status

ENUMS
-----
ChannelType: EMAIL, SMS, PUSH
NotificationStatus: PENDING, SENT, FAILED

DESIGN PATTERNS
---------------
Strategy: EmailChannel, SmsChannel and PushChannel implement the same
NotificationChannel interface. The service calls them through that interface.

Factory: ChannelFactory centralizes channel creation. The service does not
directly construct EmailChannel, SmsChannel or PushChannel.

INTERVIEW LINE
--------------
"Strategy decides how a message is sent. Factory decides which channel object
to create."

IMPLEMENTATION NOTES
--------------------
- unique_ptr owns channel objects and prevents manual memory cleanup.
- Notification stores a non-owning User pointer. The User must outlive it.
- Adding a channel in this simple design requires updating the enum, factory
  and service registration. A plug-in registry could remove these central
  updates, but is outside this exercise.
- This is a synchronous in-memory demo, not a production messaging platform.

BUILD
-----
g++ -std=c++17 notification_system.cpp -o notification_system
./notification_system
===============================================================================
*/

#include <algorithm>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

// Enums
enum class ChannelType { EMAIL, SMS, PUSH };
enum class NotificationStatus { PENDING, SENT, FAILED };

// 1. User
class User {
private:
    std::string name;
    std::string email;
    std::string phone;
    std::string deviceToken;
    std::vector<ChannelType> enabledChannels;

public:
    User(const std::string& name,
         const std::string& email,
         const std::string& phone,
         const std::string& deviceToken)
        : name(name), email(email), phone(phone), deviceToken(deviceToken) {}

    void enableChannel(ChannelType type) {
        if (!isEnabled(type)) {
            enabledChannels.push_back(type);
        }
    }

    bool isEnabled(ChannelType type) const {
        return std::find(enabledChannels.begin(), enabledChannels.end(), type)
               != enabledChannels.end();
    }

    const std::string& getName() const { return name; }
    const std::string& getEmail() const { return email; }
    const std::string& getPhone() const { return phone; }
    const std::string& getDeviceToken() const { return deviceToken; }
};

// 2. Notification
class Notification {
private:
    int id;
    const User* user; // Non-owning: User must outlive Notification.
    std::string message;
    NotificationStatus status;

public:
    Notification(int id, const User* user, const std::string& message)
        : id(id), user(user), message(message),
          status(NotificationStatus::PENDING) {}

    void setStatus(NotificationStatus newStatus) { status = newStatus; }
    NotificationStatus getStatus() const { return status; }
    int getId() const { return id; }
    const User* getUser() const { return user; }
    const std::string& getMessage() const { return message; }
};

// 3. NotificationChannel interface (Strategy)
class NotificationChannel {
public:
    virtual bool send(const User& user, const std::string& message) = 0;
    virtual ChannelType getType() const = 0;
    virtual ~NotificationChannel() = default;
};

// 4. EmailChannel
class EmailChannel : public NotificationChannel {
public:
    bool send(const User& user, const std::string& message) override {
        std::cout << "[EMAIL to " << user.getEmail() << "] "
                  << message << '\n';
        return true;
    }

    ChannelType getType() const override { return ChannelType::EMAIL; }
};

// 5. SmsChannel: fails on its first two attempts to demonstrate retry.
class SmsChannel : public NotificationChannel {
private:
    int attempts = 0;

public:
    bool send(const User& user, const std::string& message) override {
        ++attempts;

        if (attempts <= 2) {
            std::cout << "[SMS] failed (attempt " << attempts << ")\n";
            return false;
        }

        std::cout << "[SMS to " << user.getPhone() << "] "
                  << message << '\n';
        return true;
    }

    ChannelType getType() const override { return ChannelType::SMS; }
};

// 6. PushChannel
class PushChannel : public NotificationChannel {
public:
    bool send(const User& user, const std::string& message) override {
        std::cout << "[PUSH to " << user.getDeviceToken() << "] "
                  << message << '\n';
        return true;
    }

    ChannelType getType() const override { return ChannelType::PUSH; }
};

// 7. ChannelFactory (Factory)
class ChannelFactory {
public:
    static std::unique_ptr<NotificationChannel> create(ChannelType type) {
        switch (type) {
            case ChannelType::EMAIL:
                return std::make_unique<EmailChannel>();
            case ChannelType::SMS:
                return std::make_unique<SmsChannel>();
            case ChannelType::PUSH:
                return std::make_unique<PushChannel>();
        }

        return nullptr;
    }
};

// 8. NotificationService
class NotificationService {
private:
    std::vector<std::unique_ptr<NotificationChannel>> channels;
    const int maxRetries = 3;
    int nextId = 1;

public:
    NotificationService() {
        channels.push_back(ChannelFactory::create(ChannelType::EMAIL));
        channels.push_back(ChannelFactory::create(ChannelType::SMS));
        channels.push_back(ChannelFactory::create(ChannelType::PUSH));
    }

    Notification send(const User& user, const std::string& message) {
        Notification notification(nextId++, &user, message);
        bool anyChannelSucceeded = false;

        for (const auto& channel : channels) {
            if (!user.isEnabled(channel->getType())) {
                continue;
            }

            for (int attempt = 1; attempt <= maxRetries; ++attempt) {
                if (channel->send(user, message)) {
                    anyChannelSucceeded = true;
                    break;
                }
            }
        }

        notification.setStatus(anyChannelSucceeded
                                   ? NotificationStatus::SENT
                                   : NotificationStatus::FAILED);
        return notification;
    }
};

// Helper for readable status output
std::string statusToString(NotificationStatus status) {
    switch (status) {
        case NotificationStatus::PENDING: return "PENDING";
        case NotificationStatus::SENT:    return "SENT";
        case NotificationStatus::FAILED:  return "FAILED";
    }
    return "UNKNOWN";
}

// Demo
int main() {
    NotificationService service;

    User user("Akanksha", "a@mail.com", "9999999999", "token123");
    user.enableChannel(ChannelType::EMAIL);
    user.enableChannel(ChannelType::SMS);
    // PUSH remains disabled and will be skipped.

    Notification notification =
        service.send(user, "Your order A101 has shipped");

    std::cout << "Notification status: "
              << statusToString(notification.getStatus()) << '\n';

    return 0;
}
