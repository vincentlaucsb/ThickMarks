import repo from "../generated/repository.json";
export const base = import.meta.env.BASE_URL;
export const github = "https://github.com/" + repo.repo;
export const source = github + "/blob/" + repo.revision + "/";
export const release = github + "/releases" + (repo.available ? "/latest" : "");
export const download = repo.available ? "Download ThickMarks" : "Check for releases";
export const kit = base + "downloads/";
