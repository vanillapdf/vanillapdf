Signature verification guide
============================

This guide explains how to verify digital signatures in PDF documents using the Vanilla.PDF C API.

Overview
--------

PDF digital signatures use CMS (Cryptographic Message Syntax) format to store cryptographic signatures. Verification involves:

1. **Cryptographic verification** - Verify the signature matches the document content
2. **Certificate chain validation** - Validate the signer's certificate against trusted roots
3. **Algorithm strength check** - Detect weak algorithms (MD5, SHA-1, small keys)
4. **Time validation** - Optionally validate certificate at signing time

Supported signing algorithms
----------------------------

Vanilla.PDF supports signing and verification with a wide range of key types,
including modern EdDSA curves rarely supported by other PDF libraries:

.. list-table::
   :header-rows: 1
   :class: wrap
   :widths: 25 25 50

   * - Key Type
     - Digest
     - Notes
   * - RSA (up to 4096-bit)
     - SHA-256, SHA-384, SHA-512
     - Widely supported; 4096-bit recommended
   * - ECDSA (P-256, P-384, P-521)
     - SHA-256, SHA-384, SHA-512
     - Smaller keys, equivalent security to RSA
   * - Ed25519 (EdDSA)
     - SHA-512 (required by RFC 8419)
     - Fast, small signatures; modern standard. Signing requires OpenSSL 3.2 or newer,
       and requesting any other digest is rejected as an invalid parameter
   * - Ed448 (EdDSA)
     - SHAKE256
     - Verification only. Signing is rejected as not supported: RFC 8419 requires the
       ``id-shake256-len`` digest algorithm, which OpenSSL does not implement
       (`#320 <https://github.com/vanillapdf/vanillapdf/issues/320>`_)
   * - DSA (2048-bit)
     - SHA-256
     - Legacy; prefer ECDSA or EdDSA for new deployments

Signatures are validated end-to-end by the CI interoperability check against
`pdfsig (poppler-utils) <https://manpages.debian.org/testing/poppler-utils/pdfsig.1.en.html>`_
for RSA, ECDSA and DSA, and against `pyHanko <https://github.com/MatthiasValvekens/pyHanko>`_
for RSA, ECDSA and Ed25519.

Verification status codes
--------------------------

The verification result includes a status code indicating the outcome:

.. list-table::
   :header-rows: 1
   :class: wrap
   :widths: 30 70

   * - Status
     - Description
   * - :cpp:enumerator:`SignatureStatus_Valid <SignatureVerificationStatusType::SignatureStatus_Valid>`
     - Signature is cryptographically valid and certificate chain is trusted
   * - :cpp:enumerator:`SignatureStatus_Invalid <SignatureVerificationStatusType::SignatureStatus_Invalid>`
     - Signature verification failed (content modified or wrong key)
   * - :cpp:enumerator:`SignatureStatus_CertificateExpired <SignatureVerificationStatusType::SignatureStatus_CertificateExpired>`
     - Signing certificate has expired
   * - :cpp:enumerator:`SignatureStatus_CertificateNotYetValid <SignatureVerificationStatusType::SignatureStatus_CertificateNotYetValid>`
     - Certificate not yet valid (future start date)
   * - :cpp:enumerator:`SignatureStatus_CertificateUntrusted <SignatureVerificationStatusType::SignatureStatus_CertificateUntrusted>`
     - Certificate chain does not lead to a trusted root
   * - :cpp:enumerator:`SignatureStatus_WeakAlgorithm <SignatureVerificationStatusType::SignatureStatus_WeakAlgorithm>`
     - Weak cryptographic algorithm detected
   * - :cpp:enumerator:`SignatureStatus_DocumentModified <SignatureVerificationStatusType::SignatureStatus_DocumentModified>`
     - Document modified after signing
   * - :cpp:enumerator:`SignatureStatus_CertificateRevoked <SignatureVerificationStatusType::SignatureStatus_CertificateRevoked>`
     - A certificate of the chain is revoked. Only with :cpp:func:`SetCheckRevocationFlag <SignatureVerificationSettingsHandle::SignatureVerificationSettings_SetCheckRevocationFlag>`
   * - :cpp:enumerator:`SignatureStatus_RevocationUnknown <SignatureVerificationStatusType::SignatureStatus_RevocationUnknown>`
     - The revocation status of a certificate of the chain is not known: its CRL is missing, expired, not yet valid, or does not verify. Only with :cpp:func:`SetCheckRevocationFlag <SignatureVerificationSettingsHandle::SignatureVerificationSettings_SetCheckRevocationFlag>`
   * - :cpp:enumerator:`SignatureStatus_MalformedSignature <SignatureVerificationStatusType::SignatureStatus_MalformedSignature>`
     - The signature cannot be read: /Contents is not a hexadecimal string or not a CMS SignedData, /ByteRange or /Contents is missing, /ByteRange is not an even number of integers, lies outside of the file, or has ranges that overlap or do not ascend, or the signature cannot be checked (an algorithm that is not available, a missing signed attribute). Tampering is neither proven nor excluded
   * - :cpp:enumerator:`SignatureStatus_UnsupportedSignatureFormat <SignatureVerificationStatusType::SignatureStatus_UnsupportedSignatureFormat>`
     - The signature encoding is not supported: a /SubFilter other than ``adbe.pkcs7.detached`` or ``ETSI.CAdES.detached`` (for example ``adbe.pkcs7.sha1``, ``adbe.x509.rsa_sha1`` or an ``ETSI.RFC3161`` document timestamp), or a CMS that encapsulates its content

Only ``SignatureStatus_Invalid`` proves that the signed bytes do not match the signature.

Weak algorithm detection
-------------------------

The verifier detects the following weak algorithms:

**Weak Digest Algorithms:**

- MD2, MD4, MD5, SHA-1, MD5-SHA1

**Weak Signature Algorithms:**

- MD2/MD4/MD5 with RSA
- SHA-0 with RSA/DSA
- SHA-1 with RSA/DSA/ECDSA
- RIPEMD-160 with RSA, MDC2 with RSA

**Weak Key Sizes:**

- RSA keys < 2048 bits
- DSA keys < 2048 bits
- EC keys < 256 bits

Creating a trust store
----------------------

Create a trusted certificate store and load certificates:

.. literalinclude:: ../../src/vanillapdf.tools/verify.cpp
   :language: cpp
   :start-after: //! [Create trust store]
   :end-before: //! [Create trust store]
   :dedent:

Trust store directories
^^^^^^^^^^^^^^^^^^^^^^^

:cpp:func:`TrustedCertificateStore_LoadFromDirectory <TrustedCertificateStoreHandle::TrustedCertificateStore_LoadFromDirectory>`
reads an OpenSSL hashed certificate directory, not a plain directory of certificate files:

- Each certificate is a PEM file named ``<hash>.<N>``, where ``<hash>`` is the subject name hash and ``<N>`` counts up from 0. Other files are ignored.
- A missing or empty directory is not an error. Verification then reports that the certificate is untrusted.

Create the names with ``openssl rehash``:

.. code-block:: console

   openssl rehash /path/to/certs

If your OpenSSL build has no ``rehash`` command (some Windows builds), name each file by hand:

.. code-block:: console

   openssl x509 -subject_hash -noout -in ca.pem
   # prints for example 9d66eef0, then:
   copy ca.pem 9d66eef0.0

To load single certificate files instead, use
:cpp:func:`TrustedCertificateStore_AddCertificateFromPEM <TrustedCertificateStoreHandle::TrustedCertificateStore_AddCertificateFromPEM>`
or
:cpp:func:`TrustedCertificateStore_AddCertificateFromDER <TrustedCertificateStoreHandle::TrustedCertificateStore_AddCertificateFromDER>`.

CRLs for revocation checking are files named ``<hash>.r<N>`` in the same directory, or are added with
:cpp:func:`TrustedCertificateStore_AddCrlFromPEM <TrustedCertificateStoreHandle::TrustedCertificateStore_AddCrlFromPEM>`
or
:cpp:func:`TrustedCertificateStore_AddCrlFromDER <TrustedCertificateStoreHandle::TrustedCertificateStore_AddCrlFromDER>`.
In the directory:

- A CRL file must be PEM. A DER file is ignored without an error, and most CAs publish their CRLs in DER.
- ``<hash>`` is the hash of the issuer name of the CRL. ``openssl rehash`` names CRL files as well.
- A CRL file is read once. A CRL file that is replaced later is not read again. Add a new CRL with the next number (``<hash>.r1`` after ``<hash>.r0``), which is read at the next verification, or create a new store.

To convert a DER CRL and name it by hand:

.. code-block:: console

   openssl crl -inform DER -in ca.crl -outform PEM -out ca-crl.pem
   openssl crl -hash -noout -in ca-crl.pem
   # prints for example 9d66eef0, then:
   copy ca-crl.pem 9d66eef0.r0

Configuring verification settings
----------------------------------

Configure verification behavior with custom settings:

.. literalinclude:: ../../src/vanillapdf.tools/verify.cpp
   :language: cpp
   :start-after: //! [Configure verification settings]
   :end-before: //! [Configure verification settings]
   :dedent:

Available settings:

- :cpp:func:`SetSkipCertificateValidation <SignatureVerificationSettingsHandle::SignatureVerificationSettings_SetSkipCertificateValidation>` - Skip X509 chain validation (testing only)
- :cpp:func:`SetAllowWeakAlgorithmsFlag <SignatureVerificationSettingsHandle::SignatureVerificationSettings_SetAllowWeakAlgorithmsFlag>` - Allow MD5, SHA-1, small keys
- :cpp:func:`SetCheckSigningTimeFlag <SignatureVerificationSettingsHandle::SignatureVerificationSettings_SetCheckSigningTimeFlag>` - Validate the certificates at the ``signingTime`` attribute of the signature instead of the current time. The signer chooses this time, and nothing confirms it
- :cpp:func:`SetAllowPartialChainFlag <SignatureVerificationSettingsHandle::SignatureVerificationSettings_SetAllowPartialChainFlag>` - Accept a trusted intermediate CA as the end of the chain, without its root (for example the qualified CAs of the EU trusted lists)
- :cpp:func:`SetCheckRevocationFlag <SignatureVerificationSettingsHandle::SignatureVerificationSettings_SetCheckRevocationFlag>` - Check every certificate of the chain against the CRLs of the trust store. A certificate without a usable CRL gives ``SignatureStatus_RevocationUnknown``. Nothing is downloaded

Revocation is checked only with :cpp:func:`SetCheckRevocationFlag <SignatureVerificationSettingsHandle::SignatureVerificationSettings_SetCheckRevocationFlag>`, and only against the CRLs of the trust store. The verification makes no OCSP request and does not read the revocation data that the document embeds (``/DSS``).

Verifying a signature
---------------------

Call the verification API and inspect the results:

.. literalinclude:: ../../src/vanillapdf.tools/verify.cpp
   :language: cpp
   :start-after: //! [Verify signature]
   :end-before: //! [Verify signature]
   :dedent:

Certified documents
-------------------

A certified document has a certification signature (DocMDP), referenced from the permissions dictionary of the catalog. The certification states which changes the author permits after signing:

.. list-table::
   :header-rows: 1
   :class: wrap
   :widths: 40 15 45

   * - Level
     - P entry
     - Permitted changes
   * - :cpp:enumerator:`CertificationLevel_NoChanges <CertificationLevelType::CertificationLevel_NoChanges>`
     - 1
     - None
   * - :cpp:enumerator:`CertificationLevel_FormFillingAndSigning <CertificationLevelType::CertificationLevel_FormFillingAndSigning>`
     - 2 (default)
     - Filling in forms, instantiating page templates, and signing
   * - :cpp:enumerator:`CertificationLevel_FormFillingSigningAndAnnotations <CertificationLevelType::CertificationLevel_FormFillingSigningAndAnnotations>`
     - 3
     - The changes of level 2, and creating, deleting and changing annotations

Read the certification signature with :cpp:func:`Catalog_GetCertificationSignature <CatalogHandle::Catalog_GetCertificationSignature>` and its level with :cpp:func:`DigitalSignature_GetCertificationLevel <DigitalSignatureHandle::DigitalSignature_GetCertificationLevel>`:

.. literalinclude:: ../../src/vanillapdf.tools/verify.cpp
   :language: cpp
   :start-after: //! [Read certification]
   :end-before: //! [Read certification]
   :dedent:

The library reads the certification, but does not enforce it:

- A certification is only valid when its signature verifies. Verify the signature as shown above.
- The library does not check that the changes made after the certification are permitted by the level.
- The library does not check that the certification signature is the value of a signature field of the document. Compare it with the signature fields before you rely on it.

Security recommendations
------------------------

1. **Always use system trust store** — Let the OS manage trusted root certificates (:cpp:func:`TrustedCertificateStore_LoadSystemDefaults <TrustedCertificateStoreHandle::TrustedCertificateStore_LoadSystemDefaults>`)
2. **Avoid** :cpp:func:`SetSkipCertificateValidation <SignatureVerificationSettingsHandle::SignatureVerificationSettings_SetSkipCertificateValidation>` — Only use for testing self-signed certificates
3. **Avoid** :cpp:func:`SetAllowWeakAlgorithmsFlag <SignatureVerificationSettingsHandle::SignatureVerificationSettings_SetAllowWeakAlgorithmsFlag>` — Only enable when absolutely necessary for legacy documents
4. **Use** :cpp:func:`SetCheckSigningTimeFlag <SignatureVerificationSettingsHandle::SignatureVerificationSettings_SetCheckSigningTimeFlag>` **only when you trust the signer** — It helps with old documents whose certificates have expired since. The signer chooses the ``signingTime`` value, so a signer with an expired certificate can put a time in its validity period into the signature. It is not a signature timestamp
5. **Keep certificates updated** — Ensure your system's certificate store is current
6. **Use** :cpp:func:`SetAllowPartialChainFlag <SignatureVerificationSettingsHandle::SignatureVerificationSettings_SetAllowPartialChainFlag>` **only with a store you control** — With the flag, every certificate in the store is a trust anchor
7. **Use** :cpp:func:`SetCheckRevocationFlag <SignatureVerificationSettingsHandle::SignatureVerificationSettings_SetCheckRevocationFlag>` **when you need revocation** — Add current CRLs of every CA of the chain to the trust store. Check OCSP on your own when you need it: the certificate chain of the result gives the certificates to check

For a complete working example, see `verify.cpp
<https://github.com/vanillapdf/vanillapdf/blob/main/src/vanillapdf.tools/verify.cpp>`_.
