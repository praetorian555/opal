#pragma once

#include "opal/types.h"

namespace Opal
{

/** What a failed operation reports. A function that returns one cannot have its result dropped without the compiler objecting. */
enum class [[nodiscard]] ErrorCode : u8
{
    Success = 0,
    OutOfBounds = 1,
    OutOfMemory = 2,
    InvalidArgument = 3,
    EndOfString = 4,
    IncompleteSequence = 5,
    InsufficientSpace = 6,
    OSFailure = 7,
    SelfNotAllowed = 8,
    NotImplemented = 9,
    AlreadyExists = 10,
    PathNotFound = 11,
    NotEmpty = 12,
    ChannelClosed = 13,
    NotDirectory = 14,
    /** The value is not of the requested type. */
    TypeMismatch = 15,
    /** What was looked for is not there: a key in a map or a set, a value in an array. */
    NotFound = 16,
    /** A non-blocking operation had to wait, so it did nothing instead. */
    WouldBlock = 17,
    /** The peer closed the connection in an orderly way. */
    ConnectionClosed = 18,
    /** The remote host actively refused the connection. */
    ConnectionRefused = 19,
    /** The connection was torn down abruptly. */
    ConnectionReset = 20,
    /** The address is already bound by another socket. */
    AddressInUse = 21,
    /** The operation ran out of the time it was given. */
    TimedOut = 22,
    /** The promise behind a future was destroyed without a value or an error being set. */
    BrokenPromise = 23,
    /** A read needed more bytes than were left before the end of the file. */
    EndOfFile = 24,
};

/** @return The name of an error code as it is spelled in the enum, such as "OutOfMemory", or "Unknown" for a value it does not have. */
constexpr const char* GetErrorCodeName(ErrorCode code)
{
    switch (code)
    {
        case ErrorCode::Success:
            return "Success";
        case ErrorCode::OutOfBounds:
            return "OutOfBounds";
        case ErrorCode::OutOfMemory:
            return "OutOfMemory";
        case ErrorCode::InvalidArgument:
            return "InvalidArgument";
        case ErrorCode::EndOfString:
            return "EndOfString";
        case ErrorCode::IncompleteSequence:
            return "IncompleteSequence";
        case ErrorCode::InsufficientSpace:
            return "InsufficientSpace";
        case ErrorCode::OSFailure:
            return "OSFailure";
        case ErrorCode::SelfNotAllowed:
            return "SelfNotAllowed";
        case ErrorCode::NotImplemented:
            return "NotImplemented";
        case ErrorCode::AlreadyExists:
            return "AlreadyExists";
        case ErrorCode::PathNotFound:
            return "PathNotFound";
        case ErrorCode::NotEmpty:
            return "NotEmpty";
        case ErrorCode::ChannelClosed:
            return "ChannelClosed";
        case ErrorCode::NotDirectory:
            return "NotDirectory";
        case ErrorCode::TypeMismatch:
            return "TypeMismatch";
        case ErrorCode::NotFound:
            return "NotFound";
        case ErrorCode::WouldBlock:
            return "WouldBlock";
        case ErrorCode::ConnectionClosed:
            return "ConnectionClosed";
        case ErrorCode::ConnectionRefused:
            return "ConnectionRefused";
        case ErrorCode::ConnectionReset:
            return "ConnectionReset";
        case ErrorCode::AddressInUse:
            return "AddressInUse";
        case ErrorCode::TimedOut:
            return "TimedOut";
        case ErrorCode::BrokenPromise:
            return "BrokenPromise";
        case ErrorCode::EndOfFile:
            return "EndOfFile";
    }
    return "Unknown";
}

}
