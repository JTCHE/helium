Title: Resolving Keychain errors during login

URL Source: https://web.archive.org/web/20240223033420id_/https://resources.arc.net/hc/en-us/articles/20537541914135-Resolving-Keychain-errors-during-login

Markdown Content:
---
description: What is a Keychain Error?   Keychain errors occur while you're signing into an existing Arc account. The error will look something like:...
image: https://theme.zdassets.com/theme_assets/18135269/146759a81b5d69235254f6396b19dd6e93d7d3a6.svg
title: Resolving Keychain errors during login
---

 

[Skip to main content](#main-content) 

On this Page 

# What is a Keychain Error?

Keychain errors occur while you're signing into an existing Arc account. The error will look something like: "We can't save the password into your keychain. Please make sure it's unlocked." (see image below).

[](https://downloads.intercomcdn.com/i/o/743849884/f49dff2ba592fc8db4829339/CleanShot+2023-05-17+at+09.36.08%402x.png)

This keychain error can occur because Arc cannot access a specific keychain, the "Local Items" or "iCloud" keychains, on your computer. Not being able to access the desired keychain may be due to security or antivirus software installed on your computer that has locked those keychains.

# How to Resolve Keychain Errors

You can resolve Keychain errors by unlocking your keychain. To do this, follow these steps:

1. Open your Terminal, paste this in, and hit enter: `sudo security lock-keychain "$(security login-keychain | xargs)"`. See gif of this step below
2. When prompted, type your device's login password. Terminal doesn't always show keystrokes while you're typing. You'll know you were successful if you see no errors here.  
[](https://downloads.intercomcdn.com/i/o/743857010/0dafa7f81fab37f8e6c037fa/CleanShot+2023-05-17+at+09.49.45.gif)
3. Open up the "Keychain Access App". You can find this by hitting the 🔎 in your Mac Menu Bar and typing "Keychain Access"
4. Verify that the "Login" and "Local Items" are locked ( the icon will look like a closed lock 🔒) in the left sidebar.  
[](https://downloads.intercomcdn.com/i/o/743868155/f31d63d041203034ce01b710/CleanShot+2023-05-12+at+10.31.49%402x.png)
5. Right click the "login" keychain. Select the "Unlock keychain "login"..." option. Enter your device login password (see image below). Verify that the lock icon in the sidebar of Keychain Access is now in the "unlocked" state.  
[](https://downloads.intercomcdn.com/i/o/743893117/a041712c4242d2e4b2273613/CleanShot+2023-05-10+at+18.29.51%402x.png)
6. You'll then be prompted to enter the password for the "Local Items" keychain, which is going to likely be a previous device password. Change this to be the same as your current device password.  
[](https://downloads.intercomcdn.com/i/o/743894149/68fa4bd82e27032cfba45ac6/CleanShot+2023-05-10+at+18.30.02%402x.png)
7. If you were not able to unlock or complete these steps, please reach out via "Contact the Team" at the bottom of this webpage.

# Need more help?

Thanks for your patience with these login issues. Please reach out via "Contact the Team" at the bottom of this webpage.

## Related articles

* [Basic Troubleshooting in Arc](/hc/en-us/related/click?data=BAh7CjobZGVzdGluYXRpb25fYXJ0aWNsZV9pZGwrCJf8YvKVEToYcmVmZXJyZXJfYXJ0aWNsZV9pZGwrCBfu48StEjoLbG9jYWxlSSIKZW4tdXMGOgZFVDoIdXJsSSJDL2hjL2VuLXVzL2FydGljbGVzLzE5MzM1NzE0MzcyNzU5LUJhc2ljLVRyb3VibGVzaG9vdGluZy1pbi1BcmMGOwhUOglyYW5raQY%3D--23909834523529423b086ae7b0c4b2d21b9d60b2)
* [Basic Account Details](/hc/en-us/related/click?data=BAh7CjobZGVzdGluYXRpb25fYXJ0aWNsZV9pZGwrCJfcCEalEToYcmVmZXJyZXJfYXJ0aWNsZV9pZGwrCBfu48StEjoLbG9jYWxlSSIKZW4tdXMGOgZFVDoIdXJsSSI8L2hjL2VuLXVzL2FydGljbGVzLzE5NDAxNTQyMjYxOTExLUJhc2ljLUFjY291bnQtRGV0YWlscwY7CFQ6CXJhbmtpBw%3D%3D--db85492b02b8af525b2ae9ccb5db6aa34537d1a4)
* [Import Bookmarks, Logins, History, & Extensions from Your Previous Browser](/hc/en-us/related/click?data=BAh7CjobZGVzdGluYXRpb25fYXJ0aWNsZV9pZGwrCJf3Jc2VEToYcmVmZXJyZXJfYXJ0aWNsZV9pZGwrCBfu48StEjoLbG9jYWxlSSIKZW4tdXMGOgZFVDoIdXJsSSJsL2hjL2VuLXVzL2FydGljbGVzLzE5MzM1MDg5NjE2NzkxLUltcG9ydC1Cb29rbWFya3MtTG9naW5zLUhpc3RvcnktRXh0ZW5zaW9ucy1mcm9tLVlvdXItUHJldmlvdXMtQnJvd3NlcgY7CFQ6CXJhbmtpCA%3D%3D--801f74c38959309cb9121439143a9c37ca21a203)
* [I lost a tab! How do I get it back?](/hc/en-us/related/click?data=BAh7CjobZGVzdGluYXRpb25fYXJ0aWNsZV9pZGwrCJdxeLWdEjoYcmVmZXJyZXJfYXJ0aWNsZV9pZGwrCBfu48StEjoLbG9jYWxlSSIKZW4tdXMGOgZFVDoIdXJsSSJIL2hjL2VuLXVzL2FydGljbGVzLzIwNDY4NTYzNzM0OTM1LUktbG9zdC1hLXRhYi1Ib3ctZG8tSS1nZXQtaXQtYmFjawY7CFQ6CXJhbmtpCQ%3D%3D--b5c320ac5c43c70b305b7665fea96efdb2d16a20)
* [2024 Release Notes](/hc/en-us/related/click?data=BAh7CjobZGVzdGluYXRpb25fYXJ0aWNsZV9pZGwrCBf8faGkEjoYcmVmZXJyZXJfYXJ0aWNsZV9pZGwrCBfu48StEjoLbG9jYWxlSSIKZW4tdXMGOgZFVDoIdXJsSSI5L2hjL2VuLXVzL2FydGljbGVzLzIwNDk4MjkzMzI0ODIzLTIwMjQtUmVsZWFzZS1Ob3RlcwY7CFQ6CXJhbmtpCg%3D%3D--c050e4cb6064a980404279e955d3d927ba2ca691)

### Need further assistance?

[Contact the Team](/hc/requests/new)