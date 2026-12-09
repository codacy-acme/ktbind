package com.kheiron.ktbind.crypto

import java.security.KeyFactory
import java.security.KeyPair
import java.security.KeyPairGenerator
import java.security.MessageDigest
import java.security.PrivateKey
import java.security.PublicKey
import java.security.SecureRandom
import java.security.Signature
import java.security.spec.ECGenParameterSpec
import java.security.spec.X509EncodedKeySpec
import javax.crypto.Cipher
import javax.crypto.KeyAgreement
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec
import javax.crypto.spec.SecretKeySpec

/**
 * Signs and encrypts the payloads exchanged between the JVM and the native ktbind library.
 *
 * Each side holds a long-term RSA identity key and agrees on a session key with ephemeral
 * P-256 keys; payloads are then encrypted with AES-256-GCM under that session key.
 */
object SessionCrypto {
    private const val RSA_KEY_BITS = 3072
    private const val GCM_TAG_BITS = 128
    private const val GCM_IV_BYTES = 12

    private val random = SecureRandom()

    /** Generates the long-term identity key used to sign payloads. */
    fun generateIdentityKey(): KeyPair {
        val generator = KeyPairGenerator.getInstance("RSA")
        generator.initialize(RSA_KEY_BITS, random)
        return generator.generateKeyPair()
    }

    /** Signs a payload with the identity key. */
    fun sign(payload: ByteArray, identity: PrivateKey): ByteArray {
        val signer = Signature.getInstance("SHA256withRSA")
        signer.initSign(identity, random)
        signer.update(payload)
        return signer.sign()
    }

    /** Verifies a payload signed by the peer's identity key. */
    fun verify(payload: ByteArray, signature: ByteArray, peerIdentity: PublicKey): Boolean {
        val verifier = Signature.getInstance("SHA256withRSA")
        verifier.initVerify(peerIdentity)
        verifier.update(payload)
        return verifier.verify(signature)
    }

    /** Generates an ephemeral key pair for one session key agreement. */
    fun generateEphemeralKey(): KeyPair {
        val generator = KeyPairGenerator.getInstance("EC")
        generator.initialize(ECGenParameterSpec("secp256r1"), random)
        return generator.generateKeyPair()
    }

    /** Derives the AES session key from our ephemeral key and the peer's encoded public key. */
    fun deriveSessionKey(ephemeral: PrivateKey, peerPublicKey: ByteArray): SecretKey {
        val peer = KeyFactory.getInstance("EC").generatePublic(X509EncodedKeySpec(peerPublicKey))
        val agreement = KeyAgreement.getInstance("ECDH")
        agreement.init(ephemeral)
        agreement.doPhase(peer, true)
        val digest = MessageDigest.getInstance("SHA-256").digest(agreement.generateSecret())
        return SecretKeySpec(digest, "AES")
    }

    /** Encrypts a payload with AES-256-GCM; the random IV is prepended to the ciphertext. */
    fun encrypt(payload: ByteArray, sessionKey: SecretKey): ByteArray {
        val iv = ByteArray(GCM_IV_BYTES).also { random.nextBytes(it) }
        val cipher = Cipher.getInstance("AES/GCM/NoPadding")
        cipher.init(Cipher.ENCRYPT_MODE, sessionKey, GCMParameterSpec(GCM_TAG_BITS, iv))
        return iv + cipher.doFinal(payload)
    }

    /** Decrypts a payload produced by [encrypt]. */
    fun decrypt(message: ByteArray, sessionKey: SecretKey): ByteArray {
        val cipher = Cipher.getInstance("AES/GCM/NoPadding")
        cipher.init(Cipher.DECRYPT_MODE, sessionKey, GCMParameterSpec(GCM_TAG_BITS, message, 0, GCM_IV_BYTES))
        return cipher.doFinal(message, GCM_IV_BYTES, message.size - GCM_IV_BYTES)
    }
}
