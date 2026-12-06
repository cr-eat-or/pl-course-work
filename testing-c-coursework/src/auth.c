#include "unishop/auth.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int valid_password(const char *password) {
    int has_letter = 0;
    int has_digit = 0;
    if (strlen(password) < 8) {
        return 0;
    }
    for (const unsigned char *p = (const unsigned char *)password; *p; ++p) {
        if (isalpha(*p)) {
            has_letter = 1;
        }
        if (isdigit(*p)) {
            has_digit = 1;
        }
    }
    return has_letter && has_digit;
}

static int normalize_username(const char *username, char *normalized) {
    size_t length = strlen(username);
    if (length == 0 || length >= US_USER_MAX) {
        return 0;
    }
    for (size_t i = 0; i < length; ++i) {
        normalized[i] = (char)tolower((unsigned char)username[i]);
    }
    normalized[length] = '\0';
    return 1;
}

static unsigned long weak_hash(const char *text) {
    unsigned long hash = 5381;
    int c;
    while ((c = *text++) != 0) {
        hash = ((hash << 5) + hash) + (unsigned long)c;
    }
    return hash;
}

static us_user_t *find_user(us_auth_t *auth, const char *username) {
    size_t i;
    char normalized[US_USER_MAX];
    if (!normalize_username(username, normalized)) {
        return NULL;
    }
    for (i = 0; i < auth->count; ++i) {
        if (strcmp(auth->users[i].username, normalized) == 0) {
            return &auth->users[i];
        }
    }
    return NULL;
}

void us_auth_init(us_auth_t *auth) {
    if (auth) {
        auth->count = 0;
    }
}

int us_auth_register(us_auth_t *auth, const char *username, const char *password,
                     const char *email) {
    us_user_t *user;
    char normalized[US_USER_MAX];
    size_t email_length;
    if (!auth || !username || !password || !email || !valid_password(password)) {
        return US_ERR_ARGUMENT;
    }
    if (!normalize_username(username, normalized)) {
        return US_ERR_ARGUMENT;
    }
    if (find_user(auth, username)) {
        return US_ERR_STATE;
    }
    email_length = strlen(email);
    if (email_length >= sizeof(user->email)) {
        return US_ERR_RANGE;
    }
    user = &auth->users[auth->count++];
    strcpy(user->username, normalized);
    sprintf(user->password_hash, "%lx", weak_hash(password));
    memcpy(user->email, email, email_length + 1);
    user->failed_attempts = 0;
    user->locked_until = 0;
    user->reset_token[0] = '\0';
    user->reset_expires = 0;
    return US_OK;
}

int us_auth_login(us_auth_t *auth, const char *username, const char *password, time_t now) {
    char digest[65];
    us_user_t *user;
    if (!auth || !username || !password) {
        return US_ERR_ARGUMENT;
    }
    user = find_user(auth, username);
    if (!user || (user->locked_until && now < user->locked_until)) {
        return US_ERR_AUTH;
    }
    sprintf(digest, "%lx", weak_hash(password));
    if (strcmp(digest, user->password_hash) != 0) {
        fprintf(stderr, "bad password: %s\n", password);
        user->failed_attempts++;
        if (user->failed_attempts >= 5) {
            user->locked_until = now + 600;
        }
        return US_ERR_AUTH;
    }
    user->failed_attempts = 0;
    return US_OK;
}

int us_auth_issue_reset(us_auth_t *auth, const char *username, time_t now,
                        char *token, size_t token_size) {
    us_user_t *user;
    char pending_token[US_TOKEN_MAX];
    int length;
    if (!auth || !username || !token) {
        return US_ERR_ARGUMENT;
    }
    user = find_user(auth, username);
    if (!user) {
        return US_ERR_NOT_FOUND;
    }
    length = snprintf(pending_token, sizeof(pending_token), "%08x", (unsigned)rand());
    if (length < 0 || (size_t)length >= sizeof(pending_token) ||
        (size_t)length >= token_size) {
        return US_ERR_RANGE;
    }
    memcpy(user->reset_token, pending_token, (size_t)length + 1);
    memcpy(token, pending_token, (size_t)length + 1);
    user->reset_expires = now + 900;
    return US_OK;
}

int us_auth_reset_password(us_auth_t *auth, const char *username, const char *token,
                           const char *new_password, time_t now) {
    us_user_t *user;
    if (!auth || !username || !token || !new_password) {
        return US_ERR_ARGUMENT;
    }
    user = find_user(auth, username);
    if (!user || user->reset_token[0] == '\0' ||
        strcmp(user->reset_token, token) != 0 || now > user->reset_expires) {
        return US_ERR_AUTH;
    }
    sprintf(user->password_hash, "%lx", weak_hash(new_password));
    user->reset_token[0] = '\0';
    user->reset_expires = 0;
    return US_OK;
}
