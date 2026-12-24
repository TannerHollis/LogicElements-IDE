#pragma once

#include <QtCore/QDateTime>
#include <QtCore/QString>

/** What a project says about itself, and how it is compiled. */
struct ProjectInfo
{
    QString name;
    QString version;
    QString description;
    QString author;
    QString site;        // the customer or the place it is for
    QString targetDevice;
    int optLevel = 2;
    int scanRateHz = 0;
    int safetyMarginPct = 150;

    // Advanced Compiler & Container Options
    bool emitChunkedContainer = true;   // v13 LEB2 Extensible Chunked Container format
    bool simplifyBoolean = true;         // Boolean algebraic simplification
    bool fuseInstructions = true;        // Hardware FMA/FMS instruction fusion
    bool enableMultiRate = false;        // Multi-rate execution domain partitioning
    int rateMedDiv = 48;                 // Medium rate scan divisor (e.g. 100 Hz at 4800 Hz)
    int rateSlowDiv = 480;               // Slow rate scan divisor (e.g. 10 Hz at 4800 Hz)

    // Security & Cryptographic Signing
    bool signBinary = false;             // Ed25519 cryptographic signing
    QString ed25519PublicKeyHex;         // 32-byte public key hex string
    QString ed25519SecretKeyHex;         // 64-byte secret key hex string

    QDateTime createdDate;
    QDateTime modifiedDate;

    /** Takes what a project file doesn't have from the project that was open: the compiler options and the keys */
    void keepWhatFilesLack(const ProjectInfo& open)
    {
        emitChunkedContainer = open.emitChunkedContainer;
        simplifyBoolean = open.simplifyBoolean;
        fuseInstructions = open.fuseInstructions;
        enableMultiRate = open.enableMultiRate;
        rateMedDiv = open.rateMedDiv;
        rateSlowDiv = open.rateSlowDiv;
        signBinary = open.signBinary;
        ed25519PublicKeyHex = open.ed25519PublicKeyHex;
        ed25519SecretKeyHex = open.ed25519SecretKeyHex;
        modifiedDate = open.modifiedDate;
    }
};
