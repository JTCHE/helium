Title: How to set Arc Group Policies

URL Source: https://web.archive.org/web/20240328205021id_/https://resources.arc.net/hc/en-us/articles/22353769256471-How-to-set-Arc-Group-Policies

Markdown Content:
---
description: For MacOS Arc policies on MacOS are stored in ~/Library/company.thebrowser.Browser.plist You can make edits to this file by editing the...
image: https://theme.zdassets.com/theme_assets/18135269/146759a81b5d69235254f6396b19dd6e93d7d3a6.svg
title: How to set Arc Group Policies
---

 

[Skip to main content](#main-content) 

On this Page 

## For MacOS

Arc policies on MacOS are stored in

`~/Library/company.thebrowser.Browser.plist`

You can make edits to this file by editing the file itself (note that this will require using software that allows you to edit these files, such as Xcode). You may also make edits to the `.plist` file from the macOS Terminal using the following command:

`defaults write company.thebrowser.Browser.plist -[policy name] [value]`

For example, if you want to disable all Max features in Arc, you would run the following command:

`defaults write company.thebrowser.Browser.plist arcMaxDisabledByOrgPolicy true`

If the value has an array, like URLBlocklist value, it will be in the format shown below.

`defaults write company.thebrowser.Browser.plist URLBLocklist -array "<https://facebook.com>" "<https://www.example.com>"`

The bundle identifier for Release channel of Arc is company.thebrowser.Browser.

## 

## For Windows

Arc support for Group Policy on Windows is planned for Q2 2024

### Need further assistance?

[Contact the Team](/hc/requests/new)