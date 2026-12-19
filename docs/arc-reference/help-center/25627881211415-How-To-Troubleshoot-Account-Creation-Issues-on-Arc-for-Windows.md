Title: How To Troubleshoot Account Creation Issues on Arc for Windows

URL Source: https://web.archive.org/web/20240917051149id_/https://resources.arc.net/hc/en-us/articles/25627881211415-How-To-Troubleshoot-Account-Creation-Issues-on-Arc-for-Windows

Markdown Content:
---
description: Account creation blockers   There are a few circumstances that could prevent you from creating an Arc Account. You are using a managed...
image: https:/hc/theming_assets/01HZPQZ0F2XCQNFEFY41C54GGW
title: How To Troubleshoot Account Creation Issues on Arc for Windows
---

 

[Skip to main content](#main-content) 

On this Page 

## Account creation blockers 

There are a few circumstances that could prevent you from creating an Arc Account.

**You are using a managed device provided by your school or employer.** Check with your admin to verify they're not blocking any calls to Firebase, the database provider that Arc uses for login and authentication.

**You are using a VPN or Firewall.** Try disabling your VPN or Firewall to see if this resolves the issue.

**You’re attempting to create an account in a region that our database does not support** Unfortunately, our database provider (Firebase) does not service certain regions including Iran and China. We apologize for the inconvenience if your region isn't currently supported. We are always working to provide support for more regions in the future.

## How to troubleshoot

If none of these scenarios apply to you, try the following troubleshooting instructions:

1. Close Arc and press the `Windows button + R` keys.
2. Enter the following command `Arc --log-file=%TEMP%\\log.txt` then press Enter or click OK.  

3. Open File Explorer and enter `%TEMP%log.txt` in the address bar, and then press Enter.  

4. Take note of the file location of the log.txt file that appears or save it to a location you can easily remember
5. Open a new tab and [search for 'speed test' on Google](https://www.google.com/search?q=speed+test&oq=speed+test&sourceid=chrome&ie=UTF-8) to run an Internet speed test.
6. [Take a screenshot](https://support.microsoft.com/en-us/windows/use-snipping-tool-to-capture-screenshots-00246869-1843-655f-f220-97299b865f6b#ID0EDD=Windows%5F11) of the speed test results and save it in a location you can easily remember.
7. Click the Arc Menu > Help > [Contact the Team](https://resources.arc.net/hc/en-us/requests/new).
8. Enter the appropriate details to send a `Technical Issue with Arc` bug report:

  * Enter the Subject, "Can't create account - Arc for Windows"
  * Attach the log.txt file and the screenshot of your speed test results.

Related to

* [Arc for Windows ](/hc/en-us/search?content%5Ftags=01J1WH1WBS6BEZ31RRP3TB9R2H&utf8=%E2%9C%93 "Search results")
* [troubleshooting ](/hc/en-us/search?content%5Ftags=01J4Q1ZASAP9B04B7CQ796PM3H&utf8=%E2%9C%93 "Search results")
* [Arc Account ](/hc/en-us/search?content%5Ftags=01J56K8Z41ZRN51H8K4AD3SYKB&utf8=%E2%9C%93 "Search results")
* [Anti Virus ](/hc/en-us/search?content%5Ftags=01J56VHH7ZA2GQH9FVAFVFZSHM&utf8=%E2%9C%93 "Search results")

## Related articles

* [Arc for Windows - 2023/2024 Release Notes](/hc/en-us/related/click?data=BAh7CjobZGVzdGluYXRpb25fYXJ0aWNsZV9pZGwrCBf6l%2Bl5FDoYcmVmZXJyZXJfYXJ0aWNsZV9pZGwrCBeGwfROFzoLbG9jYWxlSSIKZW4tdXMGOgZFVDoIdXJsSSJOL2hjL2VuLXVzL2FydGljbGVzLzIyNTEzODQyNjQ5NjIzLUFyYy1mb3ItV2luZG93cy0yMDIzLTIwMjQtUmVsZWFzZS1Ob3RlcwY7CFQ6CXJhbmtpBg%3D%3D--08c0da59a0eb533796ee972175a43b879340c11e)
* [Basic Account Details](/hc/en-us/related/click?data=BAh7CjobZGVzdGluYXRpb25fYXJ0aWNsZV9pZGwrCJfcCEalEToYcmVmZXJyZXJfYXJ0aWNsZV9pZGwrCBeGwfROFzoLbG9jYWxlSSIKZW4tdXMGOgZFVDoIdXJsSSI8L2hjL2VuLXVzL2FydGljbGVzLzE5NDAxNTQyMjYxOTExLUJhc2ljLUFjY291bnQtRGV0YWlscwY7CFQ6CXJhbmtpBw%3D%3D--a40b1b291969dce6a73b19a3098799b931c3cc0c)
* [Basic Troubleshooting in Arc](/hc/en-us/related/click?data=BAh7CjobZGVzdGluYXRpb25fYXJ0aWNsZV9pZGwrCJf8YvKVEToYcmVmZXJyZXJfYXJ0aWNsZV9pZGwrCBeGwfROFzoLbG9jYWxlSSIKZW4tdXMGOgZFVDoIdXJsSSJDL2hjL2VuLXVzL2FydGljbGVzLzE5MzM1NzE0MzcyNzU5LUJhc2ljLVRyb3VibGVzaG9vdGluZy1pbi1BcmMGOwhUOglyYW5raQg%3D--da13b5967895cf583b3d97060abda4611f10a22c)
* [Resolving Keychain Errors During Login](/hc/en-us/related/click?data=BAh7CjobZGVzdGluYXRpb25fYXJ0aWNsZV9pZGwrCBfu48StEjoYcmVmZXJyZXJfYXJ0aWNsZV9pZGwrCBeGwfROFzoLbG9jYWxlSSIKZW4tdXMGOgZFVDoIdXJsSSJNL2hjL2VuLXVzL2FydGljbGVzLzIwNTM3NTQxOTE0MTM1LVJlc29sdmluZy1LZXljaGFpbi1FcnJvcnMtRHVyaW5nLUxvZ2luBjsIVDoJcmFua2kJ--da09045df59403de81e8312f9a19c1943e3e49dc)
* [Troubleshooting Arc for Windows Crashing on ARM-Powered Devices](/hc/en-us/related/click?data=BAh7CjobZGVzdGluYXRpb25fYXJ0aWNsZV9pZGwrCBd33ApPFzoYcmVmZXJyZXJfYXJ0aWNsZV9pZGwrCBeGwfROFzoLbG9jYWxlSSIKZW4tdXMGOgZFVDoIdXJsSSJmL2hjL2VuLXVzL2FydGljbGVzLzI1NjI4MjUyMDc1Nzk5LVRyb3VibGVzaG9vdGluZy1BcmMtZm9yLVdpbmRvd3MtQ3Jhc2hpbmctb24tQVJNLVBvd2VyZWQtRGV2aWNlcwY7CFQ6CXJhbmtpCg%3D%3D--ac4d39b25e064c9cda9764e046077f68480260cd)

### Need further assistance?

[Contact the Team](/hc/requests/new)