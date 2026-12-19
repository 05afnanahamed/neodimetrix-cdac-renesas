"""child name, BMI-for-age z, early-watch flag

Revision ID: a1b2c3d4e5f6
Revises: ecd239b5ab41
Create Date: 2026-12-19 12:00:00
"""
from typing import Sequence, Union

from alembic import op
import sqlalchemy as sa

revision: str = 'a1b2c3d4e5f6'
down_revision: Union[str, Sequence[str], None] = 'ecd239b5ab41'
branch_labels: Union[str, Sequence[str], None] = None
depends_on: Union[str, Sequence[str], None] = None


def upgrade() -> None:
    op.add_column('children', sa.Column('name', sa.String(length=120), nullable=False, server_default=''))
    op.add_column('children', sa.Column('last_watch', sa.Boolean(), nullable=False, server_default=sa.false()))
    op.add_column('measurements', sa.Column('z_bfa', sa.Float(), nullable=True))


def downgrade() -> None:
    op.drop_column('measurements', 'z_bfa')
    op.drop_column('children', 'last_watch')
    op.drop_column('children', 'name')
