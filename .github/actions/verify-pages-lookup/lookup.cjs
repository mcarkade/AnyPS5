const path = require('node:path');
const actionRoot = path.join(process.env.GITHUB_WORKSPACE, '_pages-deploy');
const core = require(path.join(actionRoot, 'node_modules', '@actions/core'));
const { getArtifactMetadata } = require(path.join(actionRoot, 'src/internal/api-client'));

async function probe() {
  const artifactName = core.getInput('artifact', { required: true });
  const expected = core.getInput('expected', { required: true });
  try {
    const artifact = await getArtifactMetadata({ artifactName });
    if (!artifact.id || artifact.name !== artifactName) {
      throw new Error('Pages lookup returned unexpected artifact metadata');
    }
    core.info(`Paired lookup found ${artifactName}`);
  } catch (error) {
    const absence = `No artifacts named "${artifactName}" were found for this workflow run.`;
    if (expected === 'either' && error instanceof Error && error.message.startsWith(absence)) {
      core.info(`Paired lookup missed ${artifactName}`);
      return;
    }
    throw error;
  }
}

probe().catch(error => core.setFailed(error.message));
