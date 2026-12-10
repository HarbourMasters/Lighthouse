# Fills the INPUT template with the checkout's git state. The GenerateGitInfo target runs this on every build, and
# configure_file leaves OUTPUT alone when nothing changed.

execute_process(
    COMMAND git branch --show-current
    OUTPUT_VARIABLE GIT_BRANCH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)

execute_process(
    COMMAND git rev-parse HEAD
    OUTPUT_VARIABLE GIT_COMMIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)

# Get only the first 7 characters of the hash
string(SUBSTRING "${GIT_COMMIT_HASH}" 0 7 GIT_COMMIT_HASH)

execute_process(
    COMMAND git describe --tags --abbrev=0 --exact-match HEAD
    OUTPUT_VARIABLE GIT_COMMIT_TAG
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)

execute_process(
    COMMAND git remote get-url origin
    OUTPUT_VARIABLE GIT_REMOTE_URL
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)

# Keep only the owner/name at the end of the URL
string(REGEX REPLACE "\\.git$" "" GIT_REPO "${GIT_REMOTE_URL}")
string(REGEX MATCH "[^/:]+/[^/:]+$" GIT_REPO "${GIT_REPO}")

# Changes to tracked files, or a submodule at another commit
execute_process(
    COMMAND git --no-optional-locks status --porcelain --untracked-files=no --ignore-submodules=untracked
    OUTPUT_VARIABLE GIT_STATUS
    ERROR_QUIET
)

if(GIT_STATUS STREQUAL "")
    set(GIT_DIRTY 0)
else()
    set(GIT_DIRTY 1)
endif()

configure_file(${INPUT} ${OUTPUT} @ONLY)
